/*
 * common.h - ST4Ever foundational types, return codes and macros
 *
 * Included by all source files. Defines the type conventions,
 * error propagation model, platform detection, utility macros,
 * and the portable mutex / thread abstractions used throughout
 * the project.
 *
 * Platform-specific implementations of st_mutex_t and st_thread_t
 * live in win/win_platform.c (Windows) and linux/lx_platform.c
 * (Linux).
 */

#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>

/* ------------------------------------------------------------------
 * Fixed-width integer aliases
 * ------------------------------------------------------------------ */

typedef uint8_t  st_u8_t;    /* Unsigned  8-bit */
typedef uint16_t st_u16_t;   /* Unsigned 16-bit */
typedef uint32_t st_u32_t;   /* Unsigned 32-bit */
typedef uint64_t st_u64_t;   /* Unsigned 64-bit */
typedef int8_t   st_i8_t;    /* Signed    8-bit */
typedef int16_t  st_i16_t;   /* Signed   16-bit */
typedef int32_t  st_i32_t;   /* Signed   32-bit */
typedef int64_t  st_i64_t;   /* Signed   64-bit */

/* ------------------------------------------------------------------
 * Return codes
 * ------------------------------------------------------------------ */

typedef enum st_error_s
{
    ST_NO_ERROR = 0,   /* Operation completed successfully            */
    ST_ERROR    = 1,   /* Operation failed - see trace log for detail */
    ST_QUIT     = 2,   /* Application shutdown request */
    ST_RETURNS
} st_error_t;

/* ------------------------------------------------------------------
 * Boolean
 * ------------------------------------------------------------------ */

typedef enum st_bool_s
{
    ST_FALSE = 0,
    ST_TRUE  = 1
} st_bool_t;

/* ------------------------------------------------------------------
 * ST4Ever Objects - used to retrieve static structures in tests
 * ------------------------------------------------------------------ */
#define ST_OBJ_TYPES    256

typedef enum st_object_s
{
    ST_UNKNOWN         = 0x00u,
    ST_MAIN_CTX        = 0x01u,
    ST_TRACE_CTX       = 0x02u,
    ST_LINE_CTX        = 0x10u,
    ST_GUI_CTX         = 0x20u,
    ST_GUI_PTF_CTX     = 0x21u,
    ST_DIR_CTX         = 0x30u,
    ST_DIR_NODE_T      = 0x31u,
	ST_DIR_FLAT_T	   = 0x32u,
	ST_DIR_VIEW_T      = 0x33u,
    ST_FILE_CTX        = 0x40u,
    ST_FILE_T          = 0x41u,
    ST_MACHINE_CTX     = 0x50u,
    ST_CPU_CTX         = 0x51u,
    ST_LOAD_CTX        = 0x55u,
    ST_EXEC_CTX        = 0x60u,
    ST_WIN_CONSOLE_CTX = 0x80u,
    ST_WIN_D2D_CTX     = 0x81u,
    ST_WIN_D2D_SPY_DT  = 0x82u,
    ST_WIN_D2D_SPY_CLR = 0x83u,
    ST_WIN_D2D_SPY_FR  = 0x84u,
    ST_WIN_D2D_SPY_DR  = 0x85u,
    ST_WIN_D2D_SPY_DL  = 0x86u,
    ST_WID_ROOT_T      = 0xA0u,
    ST_WID_LBL_T       = 0xA1u,
    ST_WID_ROW_T       = 0xA2u
} st_object_t;

#define OBJ_MAGIC  0xCAFEDECA

typedef struct st_obj_generic_s
{
    st_u32_t    ulMagic;                   /* Magic ST4Ever OO-like tag */
    st_object_t eObject;                   /* Object type for tests     */
} st_obj_generic_t;

/* Check if the pointer is a registered ST4Ever structure */
#define CHECK_OBJ(pt, type, bOK) \
    do { \
        st_obj_generic_t* obj = (void*)pt;                  \
        bOK = ST_TRUE;                                      \
        if ((st_u64_t)pt < 0xFFFFFFFFu) bOK = ST_FALSE;     \
        else if (obj->ulMagic != 0xCAFEDECA) bOK = ST_FALSE;\
        else if (obj->eObject != type) bOK = ST_FALSE;      \
    } while(0)

/* Check if the type of object is registered */
#define IS_OBJ(type, bOK) \
    do { \
        switch(type)                \
        {                           \
            case ST_DIR_NODE_T:     \
			case ST_DIR_FLAT_T:		\
            case ST_WID_LBL_T:      \
            case ST_WID_ROOT_T:     \
            case ST_WID_ROW_T:      \
                bOK = ST_TRUE;      \
                break;              \
            default:                \
                bOK = ST_FALSE;     \
                break;              \
        }                           \
    } while(0)

/* ------------------------------------------------------------------
 * Platform detection
 * ------------------------------------------------------------------ */

#if defined(_WIN32) || defined(_WIN64)
    #define ST_PLATFORM_WINDOWS
#elif defined(__linux__)
    #define ST_PLATFORM_LINUX
#else
    #error "Unsupported platform - only Windows (MSYS2) and Linux supported"
#endif

/* ------------------------------------------------------------------
 * Utility macros
 * ------------------------------------------------------------------ */

/* Suppress unused-parameter warnings */
#define ST_UNUSED(x)        ((void)(x))

/* Number of elements in a statically-allocated array */
#define ST_ARRAY_SIZE(a)    (sizeof(a) / sizeof((a)[0]))

/* Safe minimum / maximum (evaluate each argument once) */
#define ST_MIN(a, b)        ((a) < (b) ? (a) : (b))
#define ST_MAX(a, b)        ((a) > (b) ? (a) : (b))

/* ------------------------------------------------------------------
 * String / buffer size constants
 * ------------------------------------------------------------------ */

#define ST_MAX_PATH         512    /* Maximum file path length        */
#define ST_MAX_CMD          1024   /* Maximum console command length  */
#define ST_MAX_MSG          2048   /* Maximum formatted message length*/

/* ------------------------------------------------------------------
 * Application identity
 * ------------------------------------------------------------------ */

#define ST_APP_NAME         "ST4Ever"
#define ST_APP_VERSION      "0.30.7"
#define ST_APP_DESC         "Atari ST Revival Engine"

/* ------------------------------------------------------------------
 * Portable mutex abstraction
 *
 * The implementation is a thin opaque wrapper so that no platform
 * headers (windows.h, pthread.h) need to be included here.
 *
 * Implemented in:
 *   win/win_platform.c  (uses CRITICAL_SECTION)
 *   linux/lx_platform.c (uses pthread_mutex_t)
 * ------------------------------------------------------------------ */

typedef struct
{
    void *pHandle;   /* Platform-specific mutex handle (opaque)     */
} st_mutex_t;

/*
 * platform_mutex_create() - Allocate and initialise a mutex.
 *
 * Parameters:
 *   pptMutex [out] : Receives pointer to the created mutex.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on allocation or system call failure.
 */
st_error_t platform_mutex_create(st_mutex_t **pptMutex);

/*
 * platform_mutex_lock() - Acquire the mutex (blocking).
 *
 * Parameters:
 *   ptMutex [in] : Mutex to lock.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    if ptMutex is NULL or the system call fails.
 */
st_error_t platform_mutex_lock(st_mutex_t *ptMutex);

/*
 * platform_mutex_unlock() - Release the mutex.
 *
 * Parameters:
 *   ptMutex [in] : Mutex to unlock.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    if ptMutex is NULL or the system call fails.
 */
st_error_t platform_mutex_unlock(st_mutex_t *ptMutex);

/*
 * platform_mutex_destroy() - Release mutex resources.
 *
 * The pointer *pptMutex is set to NULL on success.
 *
 * Parameters:
 *   pptMutex [in/out] : Mutex to destroy.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    if pptMutex or *pptMutex is NULL.
 */
st_error_t platform_mutex_destroy(st_mutex_t **pptMutex);

/* ------------------------------------------------------------------
 * Portable thread abstraction
 *
 * Implemented in:
 *   win/win_platform.c  (uses CreateThread / HANDLE)
 *   linux/lx_platform.c (uses pthread_create)
 * ------------------------------------------------------------------ */

typedef struct
{
    void *pHandle;   /* Platform-specific thread handle (opaque)    */
} st_thread_t;

/* Thread entry point type */
typedef void (*st_thread_fn)(void *pArg);

/*
 * platform_thread_create() - Spawn a new thread.
 *
 * Parameters:
 *   pptThread [out] : Receives pointer to the created thread object.
 *   pfnEntry  [in]  : Thread function (void fn(void*)).
 *   pArg      [in]  : Argument forwarded to pfnEntry.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on failure.
 */
st_error_t platform_thread_create(st_thread_t   **pptThread,
                                   st_thread_fn    pfnEntry,
                                   void           *pArg);

/*
 * platform_thread_join() - Wait for a thread to finish.
 *
 * Parameters:
 *   ptThread [in] : Thread to join.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    if ptThread is NULL or the system call fails.
 */
st_error_t platform_thread_join(st_thread_t *ptThread);

/*
 * platform_thread_destroy() - Release thread object resources.
 *
 * Must be called after platform_thread_join(). Sets *pptThread to NULL.
 *
 * Parameters:
 *   pptThread [in/out] : Thread to destroy.
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    if pptThread or *pptThread is NULL.
 */
st_error_t platform_thread_destroy(st_thread_t **pptThread);

/*
 * platform_sleep_ms() - Sleep for the given number of milliseconds.
 *
 * Used by gui.c for spin-wait in blocking gui_msg_get().
 * TODO(UC4): replace spin-wait with condition variable.
 *
 * Parameters:
 *   uiMs [in] : Duration in milliseconds.
 */
void platform_sleep_ms(unsigned int uiMs);

/*
 * mem_alloc() - creates an empty structure of size given in parameter
 *
 * Parameters:
 *   size   [IN] : size in bytes of the memory to allocate
 *   sum    [IN/OUT] : pointer to incremented value tracking allocated bytes
 *
 * Returns:
 *   void* : A pointer to a newly allocated memory
 */
void* mem_alloc(st_object_t type, st_u32_t count, st_u32_t *sum);

/*
 * mem_free() - free given pointer and keep track of number of freed bytes
 *
 * Parameters:
 *   p      [IN] : pointer to memory to be freed
 *   size   [IN] : size in bytes of the memory to free
 *   sum    [IN/OUT] : pointer to incremented value tracking freed bytes
 *
 * Returns:
 *   void - None
 */
void mem_free(void* p, st_u32_t *sum);

#endif /* COMMON_H */
