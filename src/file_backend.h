/*
 * file_backend.h - ST4Ever file subsystem internal platform interface
 *
 * Private header: included ONLY by file.c and platform backends
 * (win/win_file.c, linux/lx_file.c).  Not part of the public API.
 *
 * Provides declaration of the file_platform_* primitives implemented
 * by each backend.  File I/O (fopen/fread/fwrite/fclose) stays
 * directly in file.c: CRT stdio is already fully portable across
 * MinGW and Linux, so wrapping it would add a layer with no platform
 * divergence to hide.  Directory enumeration and directory creation
 * are the two operations that genuinely differ per platform (Win32
 * FindFirstFileA/FindNextFileA vs POSIX opendir/readdir, _mkdir vs
 * mkdir) - those are the ones routed through this backend interface,
 * mirroring gui_backend.h / renderer_backend.h (R_FILE_1).
 */

#ifndef FILE_BACKEND_H
#define FILE_BACKEND_H

#include "file.h"
#include "common.h"

/* ------------------------------------------------------------------
 * Platform backend interface
 *
 * Implemented in win/win_file.c (Win32) and linux/lx_file.c (POSIX).
 * Called exclusively from file.c.
 * ------------------------------------------------------------------ */

/*
 * file_platform_dir_open() - Begin enumerating a directory's entries.
 *
 * Parameters:
 *   szPath   [in]  : Directory to enumerate.
 *   ppHandle [out] : Receives an opaque backend enumeration handle.
 *
 * Returns:
 *   ST_NO_ERROR on success (including an empty directory).
 *   ST_ERROR    if szPath/ppHandle is NULL, or the directory cannot
 *               be opened (does not exist, access denied).
 */
st_error_t file_platform_dir_open(const char *szPath, void **ppHandle);

/*
 * file_platform_dir_next() - Fetch the next entry name.
 *
 * '.' and '..' are never returned by the backend - filtered out
 * before this function returns to the caller.
 *
 * Parameters:
 *   pHandle [in]  : Handle from file_platform_dir_open().
 *   szName  [out] : Receives the entry name (no path), NUL-terminated.
 *   uiMax   [in]  : Size of the szName buffer.
 *   pbFound [out] : ST_TRUE if szName was filled, ST_FALSE at end of
 *                   directory (not an error).
 *
 * Returns:
 *   ST_NO_ERROR on success (including end of directory).
 *   ST_ERROR    if any parameter is NULL.
 */
st_error_t file_platform_dir_next(void      *pHandle,
                                   char      *szName,
                                   size_t     uiMax,
                                   st_bool_t *pbFound);

/*
 * file_platform_dir_close() - Release an enumeration handle.
 *
 * Idempotent: file_platform_dir_close(NULL) is a safe no-op.
 *
 * Parameters:
 *   pHandle [in] : Handle from file_platform_dir_open(), or NULL.
 *
 * Returns:
 *   ST_NO_ERROR.
 */
st_error_t file_platform_dir_close(void *pHandle);

/*
 * file_platform_mkdir() - Create a directory (single level).
 *
 * Parameters:
 *   szPath          [in]  : Directory path to create.
 *   pbAlreadyExists [out] : Set to ST_TRUE when the OS reports the
 *                           directory already exists (not an error).
 *
 * Returns:
 *   ST_NO_ERROR on success or if the directory already exists.
 *   ST_ERROR    if any parameter is NULL, or creation fails for any
 *               other reason.
 */
st_error_t file_platform_mkdir(const char *szPath,
                                st_bool_t  *pbAlreadyExists);

#endif /* FILE_BACKEND_H */
