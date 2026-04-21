function actualPixels(cssPixels) {
	return Math.floor(cssPixels * (window.devicePixelRatio ?? 1))
}

async function startGame() {
	/** @type HTMLCanvasElement */
	const canvas = document.getElementById('game-canvas');
	canvas.width = actualPixels(window.innerWidth)
	canvas.height = actualPixels(window.innerHeight)

	const gl = canvas.getContext('webgl2', {
		premultipliedAlpha: false,
		alpha: false,
	});

	if (!gl) {
		throw new Error('unable to use webgl 2');
	}

	const utf8decoder = new TextDecoder('utf-8');
	const utf8encoder = new TextEncoder('utf-8');

	/** @type WebAssembly.Memory */
	let memory;

	/** @type DataView */
	let memoryView
	let memoryPageSize = 0

	/**
	 * @param {number} stringPtr
	 * @return string
	 */
	function getStringFromWasm(stringPtr, stringLen = null) {
		if (stringLen == null) {
			stringLen = new Uint8Array(memory.buffer, stringPtr).indexOf(0);
		}
		return utf8decoder.decode(memory.buffer.slice(stringPtr, stringPtr + stringLen))
	}

	let glObjects = [null];
	let glFreeList = [];

	function createGLObject(obj) {
		if (glFreeList.length) {
			const id = glFreeList.pop()
			glObjects[id] = obj
			return id
		}
		const id = glObjects.length
		glObjects.push(obj)
		return id
	}

	function deleteGLObject(id) {
		glObjects[id] = null;
		if (id != 0) glFreeList.push(id)
	}

	function wrapGlGen(glGenObj) {
		return (n, ptr) => {
			for (let i = 0; i < n; i++) {
				memoryView.setUint32(ptr + (i * 4), createGLObject(glGenObj()), true)
			}
		}
	}

	function wrapCreate(glCreateObj) {
		return (...args) => {
			return createGLObject(glCreateObj(...args));
		}
	}

	function wrapGetiv(glGetParameter) {
		return (obj, pname, paramPtr) => {
			const param = glGetParameter(glObjects[obj], pname)
			memoryView.setInt32(paramPtr, param, true)
		}
	}

	function wrapGetInfoLog(glGetInfoLog) {
		return (obj, bufSize, lengthPtr, infoLogPtr) => {
			/** @type string */
			const log = glGetInfoLog(glObjects[obj])
			if (log) {
				let i = 0;
				for (i = 0; i < bufSize - 1 && i < log.length; i++) {
					memoryView.setUint8(infoLogPtr + i, log.charCodeAt(i))
				}
				memoryView.setUint8(infoLogPtr + bufSize - 1, 0)
				if (lengthPtr) {
					memoryView.setInt32(lengthPtr, i, true)
				}
			}
		}
	}

	function wrapDelete(glDelete) {
		return (obj) => {
			glDelete(glObjects[obj])
			deleteGLObject(obj)
		}
	}

	/** @param {number} bytes */
	function allocateMemory(bytes) {
		let ptr = memory.buffer.byteLength;
		memory.grow(Math.ceil(bytes / memoryPageSize))
		memoryView = new DataView(memory.buffer)
		return ptr
	}

	/** @type {{ path: string, node: HTMLAudioElement}[]} */
	const audioAssets = [];

	const game = await WebAssembly.instantiateStreaming(fetch('game.wasm'), {
		"env": {
			'exp': Math.exp,
			'cos': Math.cos,
			'sin': Math.sin,
			'strlen': (stringPtr) => new Uint8Array(memory.buffer, stringPtr).indexOf(0),

			'glCreateShader': wrapCreate(gl.createShader.bind(gl)),
			'glCreateProgram': wrapCreate(gl.createProgram.bind(gl)),
			'glGetUniformLocation': (program, namePtr) => {
				const nameLen = new Uint8Array(memory.buffer, namePtr).indexOf(0);
				const name = utf8decoder.decode(memory.buffer.slice(namePtr, namePtr + nameLen))
				if (!glObjects[program].locationByName) {
					glObjects[program].locationByName = {};
				} else if (glObjects[program].locationByName[name]) {
					return glObjects[program].locationByName[name]
				}

				// NOTE: delete these on program delete
				const loc = createGLObject(gl.getUniformLocation(glObjects[program], name));
				glObjects[program].locationByName[name] = loc;

				return loc;
			},

			'glGenVertexArrays': wrapGlGen(gl.createVertexArray.bind(gl)),
			'glGenBuffers': wrapGlGen(gl.createBuffer.bind(gl)),
			'glGenTextures': wrapGlGen(gl.createTexture.bind(gl)),

			'glBindVertexArray': (array) => gl.bindVertexArray(glObjects[array]),
			'glBindBuffer': (target, buffer) => gl.bindBuffer(target, glObjects[buffer]),
			'glBindTexture': (target, texture) => gl.bindTexture(target, glObjects[texture]),

			'glGetShaderiv': wrapGetiv(gl.getShaderParameter.bind(gl)),
			'glGetProgramiv': wrapGetiv(gl.getProgramParameter.bind(gl)),

			'glGetShaderInfoLog': wrapGetInfoLog(gl.getShaderInfoLog.bind(gl)),
			'glGetProgramInfoLog': wrapGetInfoLog(gl.getProgramInfoLog.bind(gl)),

			'glDeleteShader': wrapDelete(gl.deleteShader.bind(gl)),

			'glBufferData': (target, size, dataPtr, usage) => {
				if (dataPtr) {
					gl.bufferData(target, memory.buffer.slice(dataPtr, dataPtr + size), usage)
				} else {
					gl.bufferData(target, size, usage)
				}
			},
			'glBufferSubData': (target, offset, size, dataPtr) => {
				console.assert(dataPtr)
				gl.bufferSubData(target, offset, new Uint8Array(memory.buffer, dataPtr, size))
			},
			'glShaderSource': (shader, count, strPtrPtr, lengthPtr) => {
				console.assert(count == 1);
				console.assert(lengthPtr != 0);
				const strPtr = memoryView.getInt32(strPtrPtr, true);
				const strLen = memoryView.getInt32(lengthPtr, true);
				const shaderSource = utf8decoder.decode(memory.buffer.slice(strPtr, strPtr + strLen))
					.replace('#version 330 core', '#version 300 es')
				gl.shaderSource(glObjects[shader], shaderSource)
			},
			'glCompileShader': (shader) => gl.compileShader(glObjects[shader]),
			'glAttachShader': (program, shader) => gl.attachShader(glObjects[program], glObjects[shader]),
			'glLinkProgram': (program) => gl.linkProgram(glObjects[program]),
			'glVertexAttribPointer': gl.vertexAttribPointer.bind(gl),
			'glEnableVertexAttribArray': gl.enableVertexAttribArray.bind(gl),
			'glTexParameteri': (target, pname, param) => gl.texParameteri(target, pname, param),
			'glTexImage2D': (target, level, internalformat, width, height, border, format, type, dataPtr) => {
				console.assert(type == gl.UNSIGNED_BYTE)
				gl.texImage2D(target, level, internalformat, width, height, border, format, type, dataPtr ? new Uint8Array(memory.buffer, dataPtr) : null)
			},
			'glGenerateMipmap': gl.generateMipmap.bind(gl),
			'glClearColor': gl.clearColor.bind(gl),
			'glClear': gl.clear.bind(gl),
			'glUseProgram': (program) => gl.useProgram(glObjects[program]),
			'glUniformMatrix4fv': (location, count, transpose, valuePtr) => {
				console.assert(count == 1)
				gl.uniformMatrix4fv(glObjects[location], transpose, new Float32Array(memory.buffer, valuePtr, 16))
			},
			'glUniformMatrix3fv': (location, count, transpose, valuePtr) => {
				console.assert(count == 1)
				gl.uniformMatrix3fv(glObjects[location], transpose, new Float32Array(memory.buffer, valuePtr, 9))
			},
			'glUniform1f': (location, v0) => gl.uniform1f(glObjects[location], v0),
			'glUniform2f': (location, v0, v1) => gl.uniform2f(glObjects[location], v0, v1),
			'glUniform3f': (location, v0, v1, v2) => gl.uniform3f(glObjects[location], v0, v1, v2),
			'glUniform4f': (location, v0, v1, v2, v3) => gl.uniform4f(glObjects[location], v0, v1, v2, v3),
			'glUniform1i': (location, v0) => gl.uniform1i(glObjects[location], v0),

			'glViewport': gl.viewport.bind(gl),
			'glDrawArrays': gl.drawArrays.bind(gl),
			'glDrawElements': gl.drawElements.bind(gl),
			'glEnable': gl.enable.bind(gl),
			'glDisable': gl.disable.bind(gl),
			'glBlendFunc': gl.blendFunc.bind(gl),
			'glFlush': gl.flush.bind(gl),
			'glDeleteTextures': (n, texturePtr) => {
				for (let i = 0; i < n; i++) {
					let obj = memoryView.getUint32(texturePtr + (i*4), true);
					gl.deleteTexture(glObjects[obj]);
					deleteGLObject(obj);
				}
			},
			'glGenFramebuffers': wrapGlGen(gl.createFramebuffer.bind(gl)),
			'glBindFramebuffer': (target, framebuffer) => gl.bindFramebuffer(target, glObjects[framebuffer]),
			'glFramebufferTexture2D': (target, attachment, textarget, texture, level) => gl.framebufferTexture2D(target, attachment, textarget, glObjects[texture], level),
			'glActiveTexture': (texture) => gl.activeTexture(texture),
			'glTexImage2DMultisample': (target, samples, internalformat, width, height, fixedsamplelocations) => {
				throw new Error('tried to use glTexImage3DMultisample')
			},
			'glBlitFramebuffer': gl.blitFramebuffer.bind(gl),
			'glCheckFramebufferStatus': gl.checkFramebufferStatus.bind(gl),
			'glFramebufferRenderbuffer': (target, attachment, renderbuffertarget, renderbuffer) => gl.framebufferRenderbuffer(target, attachment, renderbuffertarget, glObjects[renderbuffer]),
			'glGenRenderbuffers': wrapGlGen(gl.createRenderbuffer.bind(gl)),
			'glDeleteRenderbuffers': (n, renderbufferPtr) => {
				for (let i = 0; i < n; i++) {
					let obj = memoryView.getUint32(renderbufferPtr + i, true);
					gl.deleteRenderbuffer(glObjects[obj]);
					deleteGLObject(obj);
				}
			},
			'glBindRenderbuffer': (target, renderbuffer) => gl.bindRenderbuffer(target, glObjects[renderbuffer]),
			'glRenderbufferStorage': gl.renderbufferStorage.bind(gl),
			'glRenderbufferStorageMultisample': gl.renderbufferStorageMultisample.bind(gl),
			'glGetIntegerv': (pname, valuePtr) => memoryView.setInt32(valuePtr, gl.getParameter(pname), true),

			'web_log_handler': (msg, msgLen) => {
				console.log(getStringFromWasm(msg, msgLen));
			},
			'web_assert_fail_implementation': (message, filename, lineno) => {
				const msg = getStringFromWasm(message)
				const file = getStringFromWasm(filename)

				throw new Error(file + ':' + lineno + ' ' + msg);
			},
			/** @param {number} asset */
			'web_set_asset_path_lookup': (asset, assetPathPtr) => {
				const path = './' + getStringFromWasm(assetPathPtr)
				const node = new Audio(path);

				audioAssets[asset] = {
					path,
					node,
				}
			},
			/** @param {number} asset */
			'web_play_audio': (asset) => {
				console.log('play:', audioAssets[asset].path);
				try {
					audioAssets[asset].node.play()
				} catch (err) {
					console.error(err)
				}
			},
			'web_save_data': (chosenNamePtr, chosenPronoun, sceneIdx, falaIdx) => {
				let chosenName = getStringFromWasm(chosenNamePtr);
				localStorage.setItem("chosenName", chosenName);
				localStorage.setItem("chosenPronoun", chosenPronoun);
				localStorage.setItem("sceneIdx", sceneIdx);
				localStorage.setItem("falaIdx", falaIdx);
			},
			'web_load_data': (chosenNamePtr, chosenPronounPtr, sceneIdxPtr, falaIdxPtr) => {
				/** @type string */
				let chosenName = localStorage.getItem("chosenName");
				if (chosenName) {
					utf8encoder.encodeInto(chosenName, new Uint8Array(memory.buffer, chosenNamePtr, 21));
				}
				let chosenPronoun = localStorage.getItem("chosenPronoun") ?? 0;
				let sceneIdx = localStorage.getItem("sceneIdx") ?? 0;
				let falaIdx = localStorage.getItem("falaIdx") ?? 0;
				memoryView.setInt32(chosenPronounPtr, +chosenPronoun, true);
				memoryView.setUint32(sceneIdxPtr, +sceneIdx, true);
				memoryView.setUint32(falaIdxPtr, +falaIdx, true);
			},

			/** @param {number} pathPtr
			 * @param {number} targetPtr */
			'web_load_font_texture': async (pathPtr, targetPtr) => {
				const image = new Image();
				image.onload = () => {
					const texture = gl.createTexture();
					const textureLoc = createGLObject(texture);

					gl.bindTexture(gl.TEXTURE_2D, texture);
					gl.texImage2D(gl.TEXTURE_2D, 0, gl.R8, gl.RED, gl.UNSIGNED_BYTE, image);

					memoryView.setUint32(targetPtr, textureLoc, true);
				};
				image.src = getStringFromWasm(pathPtr);
				console.log('start loading ', image.src);
			},

			/** @param {number} pathPtr
			 * @param {number} targetPtr */
			'web_load_spritesheet_texture': async (pathPtr, targetPtr) => {
				const image = new Image();
				image.onload = () => {
					const texture = gl.createTexture();
					const textureLoc = createGLObject(texture);

					gl.bindTexture(gl.TEXTURE_2D, texture);
					gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, image);

					memoryView.setUint32(targetPtr, textureLoc, true);
				};
				image.src = getStringFromWasm(pathPtr);
				console.log('start loading ', image.src);
			},
		},
	})

	memory = game.instance.exports.memory;
	memoryPageSize = memory.buffer.byteLength / memory.grow(0)
	memoryView = new DataView(memory.buffer)

	game.instance.exports.web_input_set_mouse(canvas.width / 2, canvas.height / 2);
	canvas.onmousemove = (ev) => {
		game.instance.exports.web_input_set_mouse(actualPixels(ev.offsetX), actualPixels(ev.offsetY));
	}

	canvas.onmousedown = (ev) => {
		ev.preventDefault();
		if (ev.button == 0) {
			game.instance.exports.web_input_set_button_1_down(true);
		} else if (ev.button == 2) {
			game.instance.exports.web_input_set_button_2_down(true);
		} else if (ev.button == 1) {
			game.instance.exports.web_input_set_button_3_down(true);
		}
	}

	canvas.onmouseup = (ev) => {
		if (ev.button == 0) {
			game.instance.exports.web_input_set_button_1_down(false);
		} else if (ev.button == 2) {
			game.instance.exports.web_input_set_button_2_down(false);
		} else if (ev.button == 1) {
			game.instance.exports.web_input_set_button_3_down(false);
		}
	}

	canvas.ontouchstart = (ev) => {
		ev.preventDefault()
		game.instance.exports.web_input_set_mouse(actualPixels(ev.touches[0].clientX), actualPixels(ev.touches[0].clientY));
		game.instance.exports.web_input_set_button_1_down(true);
	}

	canvas.ontouchend = (ev) => {
		ev.preventDefault()
		game.instance.exports.web_input_set_mouse(actualPixels(ev.changedTouches[0].clientX), actualPixels(ev.changedTouches[0].clientY));
		game.instance.exports.web_input_set_button_1_down(false);
	}

	canvas.ontouchmove = (ev) => {
		ev.preventDefault()
	}

	window.onresize = () => {
		canvas.width = actualPixels(window.innerWidth)
		canvas.height = actualPixels(window.innerHeight)
		console.log(canvas.width, canvas.height);
		game.instance.exports.web_plataform_set_size(canvas.width, canvas.height);
	}

	/** @type DOMHighResTimeStamp */
	let lastTime = document.timeline.currentTime;

	/** @param {DOMHighResTimeStamp} timestamp */
	const update_and_render = (timestamp) => {
		const dt = (timestamp - lastTime) / 1000;

		const gamepad = navigator.getGamepads()?.find(g => g);
		if (gamepad) {
			if (gamepad.axes.length >= 4 && gamepad.buttons.length >= 16) {
				const left_stick_x = gamepad.axes[0];
				const left_stick_y = gamepad.axes[1];
				const right_stick_x = gamepad.axes[2];
				const right_stick_y = gamepad.axes[3];

				let left_trigger = gamepad.buttons[6].value;
				let right_trigger = gamepad.buttons[7].value;
				if (gamepad.axes.length >= 6) {
					left_trigger = (gamepad.axes[4] + 1) / 2;
					right_trigger = (gamepad.axes[5] + 1) / 2;
				}

				const x_button = gamepad.buttons[0];
				const start_button = gamepad.buttons[9];
				const dpad_up = gamepad.buttons[12];
				const dpad_down = gamepad.buttons[13];
				const dpad_left = gamepad.buttons[14];
				const dpad_right = gamepad.buttons[15];

				game.instance.exports.web_input_set_gamepad(
					left_stick_x, left_stick_y,
					right_stick_x, right_stick_y,
					left_trigger, right_trigger,
					x_button, start_button,
					dpad_up, dpad_down,
					dpad_left, dpad_right,
				);
			}
		}

		game.instance.exports.web_update_and_render(dt);

		lastTime = timestamp;
		requestAnimationFrame(update_and_render)
	}

	canvas.width = window.innerWidth
	canvas.height = window.innerHeight
	game.instance.exports.web_plataform_set_size(canvas.width, canvas.height);
	requestAnimationFrame(update_and_render)
}


document.addEventListener('DOMContentLoaded', () => {
	startGame();
})
