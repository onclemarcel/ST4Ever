/*
 * win_file.c - ST4Ever Windows backend for the file subsystem
 *
 * Implements the file_platform_* interface (file_backend.h) declared
 * for file.c: directory enumeration via FindFirstFileA/FindNextFileA/
 * FindClose, and directory creation via _mkdir.  file.c itself never
 * calls a Win32 API directly (R_FILE_1) - every platform difference
 * lives here, mirroring win_gui.c/win_D2D.c for gui.c/renderer.c.
 */

#include "../src/common.h"
#include "../src/file.h"
#include "../src/file_backend.h"
#include "../src/trace.h"

#ifdef ST_PLATFORM_WINDOWS

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>   /* _mkdir */
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* ------------------------------------------------------------------
 * Directory enumeration handle
 * ------------------------------------------------------------------ */

typedef struct win_file_dir_s
{
    HANDLE           hFind;
    WIN32_FIND_DATAA tFd;
    st_bool_t        bPending; /* tFd already holds an unconsumed entry */
} win_file_dir_t;

st_error_t file_platform_dir_open(const char *szPath, void **ppHandle)
{
    win_file_dir_t *ptDir;
    char            szPat[ST_MAX_PATH + 3]; /* +3 for "\\*\0" */
    int             iLen;

    LOG_TRACE("szPath='%s'", szPath ? szPath : "(null)");

    /* -- [WIN_FILE]1. Reject NULL szPath or ppHandle -- */
    if (szPath == NULL || ppHandle == NULL)
    {
        LOG_ERROR("NULL parameter: szPath=%p ppHandle=%p",
                  (void *)szPath, (void *)ppHandle);
        return ST_ERROR;
    }

    /* -- [WIN_FILE]2. Build the "path\*" search pattern; reject if too long -- */
    iLen = snprintf(szPat, sizeof(szPat), "%s\\*", szPath);
    if (iLen < 0 || iLen >= (int)sizeof(szPat))
    {
        LOG_ERROR("path too long: '%s'", szPath);
        return ST_ERROR;
    }

    /* -- [WIN_FILE]3. Allocate the enumeration handle -- */
    ptDir = (win_file_dir_t *)malloc(sizeof(win_file_dir_t));
    if (ptDir == NULL)
    {
        LOG_ERROR("malloc failed for win_file_dir_t");
        return ST_ERROR;
    }

    /* -- [WIN_FILE]4. FindFirstFileA() failure -> free the handle, ST_ERROR -- */
    ptDir->hFind = FindFirstFileA(szPat, &ptDir->tFd);
    if (ptDir->hFind == INVALID_HANDLE_VALUE)
    {
        LOG_ERROR("FindFirstFileA('%s') failed: %lu",
                  szPat, GetLastError());
        free(ptDir);
        return ST_ERROR;
    }

    /* -- [WIN_FILE]5. Mark the first entry pending and return the handle -- */
    ptDir->bPending = ST_TRUE;
    *ppHandle = ptDir;
    return ST_NO_ERROR;
}

st_error_t file_platform_dir_next(void      *pHandle,
                                   char      *szName,
                                   size_t     uiMax,
                                   st_bool_t *pbFound)
{
    win_file_dir_t *ptDir;

    // No LOG_TRACE - R22: called once per directory entry in a scan
    // loop, would flood the log.

    /* -- [WIN_FILE]6. Reject NULL/invalid parameters -- */
    if (pHandle == NULL || szName == NULL || uiMax == 0 || pbFound == NULL)
    {
        LOG_ERROR("NULL/invalid parameter: pHandle=%p szName=%p "
                  "uiMax=%zu pbFound=%p",
                  pHandle, (void *)szName, uiMax, (void *)pbFound);
        return ST_ERROR;
    }

    ptDir    = (win_file_dir_t *)pHandle;
    *pbFound = ST_FALSE;

    for (;;)
    {
        /* -- [WIN_FILE]7. Consume the pending first entry or call FindNextFileA() -- */
        if (ptDir->bPending)
        {
            ptDir->bPending = ST_FALSE;
        }
        else if (!FindNextFileA(ptDir->hFind, &ptDir->tFd))
        {
            /* -- [WIN_FILE]8. End of directory -> ST_NO_ERROR, *pbFound=FALSE -- */
            return ST_NO_ERROR; /* end of directory */
        }

        /* -- [WIN_FILE]9. Skip "." and ".." entries -- */
        if (strcmp(ptDir->tFd.cFileName, ".")  == 0) continue;
        if (strcmp(ptDir->tFd.cFileName, "..") == 0) continue;

        /* -- [WIN_FILE]10. Copy the entry name into the caller's buffer -- */
        strncpy(szName, ptDir->tFd.cFileName, uiMax - 1);
        szName[uiMax - 1] = '\0';
        *pbFound = ST_TRUE;
        return ST_NO_ERROR;
    }
}

st_error_t file_platform_dir_close(void *pHandle)
{
    win_file_dir_t *ptDir;

    // No LOG_TRACE - R22: trivial handle-release helper (FindClose +
    // free), no side effect worth logging.

    /* -- [WIN_FILE]11. NULL handle is a safe idempotent no-op -- */
    if (pHandle == NULL)
    {
        return ST_NO_ERROR; /* idempotent */
    }

    /* -- [WIN_FILE]12. FindClose() the handle and free it -- */
    ptDir = (win_file_dir_t *)pHandle;
    FindClose(ptDir->hFind);
    free(ptDir);
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Directory creation
 * ------------------------------------------------------------------ */

st_error_t file_platform_mkdir(const char *szPath, st_bool_t *pbAlreadyExists)
{
    int iRet;

    LOG_TRACE("szPath='%s'", szPath ? szPath : "(null)");

    /* -- [WIN_FILE]13. Reject NULL szPath or pbAlreadyExists -- */
    if (szPath == NULL || pbAlreadyExists == NULL)
    {
        LOG_ERROR("NULL parameter: szPath=%p pbAlreadyExists=%p",
                  (void *)szPath, (void *)pbAlreadyExists);
        return ST_ERROR;
    }

    *pbAlreadyExists = ST_FALSE;

    /* -- [WIN_FILE]14. _mkdir() the directory -- */
    iRet = _mkdir(szPath);
    if (iRet != 0)
    {
        /* -- [WIN_FILE]15. EEXIST is not an error, set bAlreadyExists -- */
        if (errno == EEXIST)
        {
            *pbAlreadyExists = ST_TRUE;
            return ST_NO_ERROR;
        }
        /* -- [WIN_FILE]16. Any other failure -> LOG_ERROR + ST_ERROR -- */
        LOG_ERROR("_mkdir('%s') failed: %s", szPath, strerror(errno));
        return ST_ERROR;
    }

    return ST_NO_ERROR;
}

#endif /* ST_PLATFORM_WINDOWS */
