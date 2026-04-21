#if defined(_WIN32)
#include "windows_impl.h"
#elif defined(__linux__)
#include "linux_impl.h"
#endif

#include "../game.c"
#include "../msk/gl/renderer_opengl.c"
