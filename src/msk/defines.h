#ifndef GAME_DEFINES_H
#define GAME_DEFINES_H
#ifndef NO_GAME_NUMBER_TYPES // Define if the plataform needs to use other typedefs

#include <stdint.h>  // IWYU pragma: export
#include <stdbool.h>  // IWYU pragma: export
#include <stddef.h>  // IWYU pragma: export

typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef float f32;
typedef double f64;
typedef i32 b32;

typedef size_t usize;

#define UMAX(bits) ((1 << (bits)) - 1)
#define SMAX(bits) ((1 << (bits - 1)) - 1)
#define SMIN(bits) (-(1 << (bits - 1)))

#define U16_MAX UMAX(16)
#define S16_MAX SMAX(16)
#define S16_MIN SMIN(16)

#define U64_MAX ((u64)-1)

#define STRINGIFY_aux(x) #x
#define STRINGIFY(x) STRINGIFY_aux(x)

#endif // NO_GAME_NUMBER_TYPES

#ifndef NO_GAME_ATOMICS // Define if the plataform needs to use something else for atomics

#define AtomicStore(ptr, value) __atomic_store_n(ptr, value, __ATOMIC_SEQ_CST)
#define AtomicLoad(ptr) __atomic_load_n(ptr, __ATOMIC_SEQ_CST)
#define AtomicCompareExchange(ptr, expected_ptr, value) __atomic_compare_exchange_n(ptr, expected_ptr, value, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)

#endif // NO_GAME_ATOMICS

#ifndef MSK_ASSERT_NOOP // Define if no asserts are wanted

// Asserts, plataforms should implement this function (or define MSK_ASSERT_NOOP)
static void msk_assert_impl(bool condition, const char* message, const char* file, int lineno);

#define Assert(condition) msk_assert_impl((condition), "assertion failed: " #condition, __FILE__, __LINE__)
#define TODO_HandleError(error) msk_assert_impl(!(error), "unhandled error: " #error, __FILE__, __LINE__)

#else
#define Assert(condition) ((bool)(condition))
#define TODO_HandleError(error) ((bool)(error))
#endif // MSK_ASSERT_NOOP

#define ArrayLen(array) (size_t)(sizeof(array)/sizeof(array[0]))
#define Unused(thing) ((void)(thing))

#define KB(n) ((n)*(u64)(1024))
#define MB(n) (KB(n)*(u64)(1024))
#define GB(n) (MB(n)*(u64)(1024))
#define TB(n) (GB(n)*(u64)(1024))

#define US_IN_SECS 1000000
#define NS_IN_SECS 1000000000

#define defer_loop(start, end) for (bool defer_loop_continue##__LINE__ = ((start), true); defer_loop_continue##__LINE__; defer_loop_continue##__LINE__ = ((end), false))
#define type_of(x) __typeof__(x)
#define align_of(x) __alignof__(x)

#define BitMatch(bits, expect, mask) (((type_of(bits))(bits) & (type_of(bits))(mask)) == ((type_of(bits))(expect) & (type_of(bits))(mask)))

#define GAME_API_EXPORT

#define noop (void)(0)

#define SerializedPtr(type) union { type ptr; u64 idx; }

// For bvec types -> bool
#define all(vec) __builtin_reduce_and(!!(vec))
#define any(vec) __builtin_reduce_or(!!(vec))

#endif // GAME_DEFINES_H

