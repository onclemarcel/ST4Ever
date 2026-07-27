/*
 * file.c - ST4Ever portable file system abstraction
 *
 * UC6: file_stat, file_open/read/write/close, file_mkdir,
 *      file_list_dir.
 *
 * Implementation strategy:
 *   - File I/O  : CRT fopen/fread/fwrite/fclose (fully portable,
 *                 no backend needed).
 *   - stat      : POSIX stat(), available via MinGW without any
 *                 Win32 header.
 *   - Directory enumeration and mkdir: routed through the
 *     file_platform_xxx backend interface (file_backend.h), the same
 *     pattern gui.c/renderer.c use for gui_platform_xxx /
 *     renderer_platform_xxx.  Implemented in win/win_file.c (Win32
 *     FindFirstFileA/FindNextFileA + _mkdir) and, in the future,
 *     linux/lx_file.c (POSIX opendir/readdir + mkdir).  This file
 *     itself contains no platform #ifdef (R_FILE_1).
 *
 * The file_t struct is intentionally opaque (defined here, not in
 * file.h) so callers cannot manipulate FILE * directly.
 */

#include "file.h"
#include "file_backend.h"
#include "trace.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>

#include <sys/stat.h>

/* ------------------------------------------------------------------
 * Internal helpers
 * ------------------------------------------------------------------ */

/*
 * file_extract_ext() - Fill szExt with the lowercase extension of
 * szName (without the dot).  Sets szExt[0]='\0' if none found.
 *
 * Parameters:
 *   szName [in]  : File name or path to extract the extension from.
 *   szExt  [out] : Receives the lowercase extension (no dot), or "".
 *   uiMax  [in]  : Size of the szExt buffer.
 *
 * Returns:
 *   Void.
 *
 * This helper is currently called by:
 *   - file_stat() ([FILE]8) - tested whenever file_stat() runs on an
 *     existing path with an extension.
 */
static void file_extract_ext(const char *szName,
                               char       *szExt,
                               size_t      uiMax)
{
    const char *pDot;
    const char *p;
    size_t      uiIdx;

    szExt[0] = '\0';

    /* -- [FILE]1. Reject NULL szName or a zero-length output buffer -- */
    if (szName == NULL || uiMax == 0)
    {
        return;
    }

    /* -- [FILE]2. Scan for the last '.' after the last path separator -- */
    pDot = NULL;
    for (p = szName; *p != '\0'; p++)
    {
        if (*p == '.')
        {
            pDot = p;
        }
        else if (*p == '/' || *p == '\\')
        {
            pDot = NULL; /* reset: dot was in a directory component */
        }
    }

    /* -- [FILE]3. No extension or trailing dot -> leave szExt empty -- */
    if (pDot == NULL || pDot[1] == '\0')
    {
        return; /* no extension or trailing dot */
    }

    pDot++; /* skip the dot */

    /* -- [FILE]4. Copy the lowercase extension into the output buffer -- */
    uiIdx = 0;
    while (*pDot != '\0' && uiIdx < uiMax - 1)
    {
        szExt[uiIdx++] = (char)tolower((unsigned char)*pDot);
        pDot++;
    }
    szExt[uiIdx] = '\0';
}

/* ------------------------------------------------------------------
 * Public API — query
 * ------------------------------------------------------------------ */

st_error_t file_stat(const char *szPath, file_stat_t *ptStat)
{
    struct stat tSt;
    int         iRet;

    /* -- [FILE]5. Reject NULL szPath or ptStat -- */
    if (szPath == NULL || ptStat == NULL)
    {
        LOG_ERROR("NULL parameter: szPath=%p ptStat=%p",
                  (void *)szPath, (void *)ptStat);
        return ST_ERROR;
    }

    /* -- [FILE]6. Zero the output struct before filling it -- */
    memset(ptStat, 0, sizeof(file_stat_t));

    iRet = stat(szPath, &tSt);

    /* -- [FILE]7. Non-existent path is not an error - bExists stays FALSE -- */
    if (iRet != 0)
    {
        /* Non-existent path is not an error — bExists stays ST_FALSE */
        ptStat->bExists = ST_FALSE;
        return ST_NO_ERROR;
    }

    /* -- [FILE]8. Fill bExists/bIsDir/uiSize/szExt from the stat() result -- */
    ptStat->bExists = ST_TRUE;
    ptStat->bIsDir  = S_ISDIR(tSt.st_mode) ? ST_TRUE : ST_FALSE;
    ptStat->uiSize  = (st_u64_t)tSt.st_size;

    file_extract_ext(szPath, ptStat->szExt, sizeof(ptStat->szExt));

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public API — file I/O
 * ------------------------------------------------------------------ */

st_error_t file_open(const char  *szPath,
                      file_mode_t  eMode,
                      file_t     **pptFile)
{
    file_t     *ptFile;
    const char *szFopenMode;

    LOG_TRACE("szPath='%s' eMode=%d", szPath ? szPath : "(null)", (int)eMode);

    /* -- [FILE]9. Reject NULL szPath or pptFile -- */
    if (szPath == NULL || pptFile == NULL)
    {
        LOG_ERROR("NULL parameter: szPath=%p pptFile=%p",
                  (void *)szPath, (void *)pptFile);
        return ST_ERROR;
    }

    /* -- [FILE]10. Map file_mode_t to an fopen() mode string -- */
    switch (eMode)
    {
    case FILE_MODE_READ:   szFopenMode = "rb";  break;
    case FILE_MODE_WRITE:  szFopenMode = "wb";  break;
    case FILE_MODE_APPEND: szFopenMode = "ab";  break;
    default:
        LOG_ERROR("unknown file mode %d", (int)eMode);
        return ST_ERROR;
    }

    /* -- [FILE]11. Allocate the file_t handle -- */
    ptFile = (file_t *)malloc(sizeof(file_t));
    if (ptFile == NULL)
    {
        LOG_ERROR("malloc failed for file_t");
        return ST_ERROR;
    }

    /* -- [FILE]12. fopen() failure -> free the handle and ST_ERROR -- */
    ptFile->pHandle = fopen(szPath, szFopenMode);
    if (ptFile->pHandle == NULL)
    {
        LOG_ERROR("fopen('%s', '%s') failed: %s",
                  szPath, szFopenMode, strerror(errno));
        free(ptFile);
        return ST_ERROR;
    }

    /* -- [FILE]13. Fill the handle fields and hand it back to the caller -- */
    ptFile->eMode = eMode;
    strncpy(ptFile->szPath, szPath, ST_MAX_PATH - 1);
    ptFile->szPath[ST_MAX_PATH - 1] = '\0';

    *pptFile = ptFile;

    LOG_INFO("opened '%s' mode=%d", szPath, (int)eMode);
    return ST_NO_ERROR;
}

st_error_t file_read(file_t *ptFile,
                      void   *pBuf,
                      size_t  uiLen,
                      size_t *puiRead)
{
    size_t uiGot;

    /* -- [FILE]14. Reject NULL ptFile, pBuf or puiRead -- */
    if (ptFile == NULL || pBuf == NULL || puiRead == NULL)
    {
        LOG_ERROR("NULL parameter: ptFile=%p pBuf=%p puiRead=%p",
                  (void *)ptFile, pBuf, (void *)puiRead);
        return ST_ERROR;
    }

    /* -- [FILE]15. uiLen==0 short-circuits to *puiRead=0 -- */
    if (uiLen == 0)
    {
        *puiRead = 0;
        return ST_NO_ERROR;
    }

    /* -- [FILE]16. fread() and report the byte count actually read -- */
    uiGot    = fread(pBuf, 1, uiLen, ptFile->pHandle);
    *puiRead = uiGot;

    /* -- [FILE]17. Short read + ferror() -> ST_ERROR -- */
    if (uiGot < uiLen && ferror(ptFile->pHandle))
    {
        LOG_ERROR("fread error on '%s': %s",
                  ptFile->szPath, strerror(errno));
        return ST_ERROR;
    }

    return ST_NO_ERROR;
}

st_error_t file_write(file_t     *ptFile,
                       const void *pBuf,
                       size_t      uiLen)
{
    size_t uiWritten;

    /* -- [FILE]18. Reject NULL ptFile or pBuf -- */
    if (ptFile == NULL || pBuf == NULL)
    {
        LOG_ERROR("NULL parameter: ptFile=%p pBuf=%p",
                  (void *)ptFile, pBuf);
        return ST_ERROR;
    }

    /* -- [FILE]19. Reject uiLen==0 -- */
    if (uiLen == 0)
    {
        LOG_ERROR("file_write called with uiLen == 0");
        return ST_ERROR;
    }

    /* -- [FILE]20. fwrite() and detect a short write -> ST_ERROR -- */
    uiWritten = fwrite(pBuf, 1, uiLen, ptFile->pHandle);

    if (uiWritten != uiLen)
    {
        LOG_ERROR("fwrite short write on '%s': wrote %zu of %zu: %s",
                  ptFile->szPath, uiWritten, uiLen, strerror(errno));
        return ST_ERROR;
    }

    return ST_NO_ERROR;
}

st_error_t file_close(file_t **pptFile)
{
    int iRet;

    /* -- [FILE]21. Reject NULL pptFile -- */
    if (pptFile == NULL)
    {
        LOG_ERROR("pptFile is NULL");
        return ST_ERROR;
    }

    /* -- [FILE]22. *pptFile==NULL is a safe idempotent no-op -- */
    if (*pptFile == NULL)
    {
        return ST_NO_ERROR; /* idempotent */
    }

    /* -- [FILE]23. fclose() failure -> free the handle, ST_ERROR -- */
    iRet = fclose((*pptFile)->pHandle);
    if (iRet != 0)
    {
        LOG_ERROR("fclose('%s') failed: %s",
                  (*pptFile)->szPath, strerror(errno));
        free(*pptFile);
        *pptFile = NULL;
        return ST_ERROR;
    }

    /* -- [FILE]24. Free the handle and NULL the caller's pointer -- */
    LOG_INFO("closed '%s'", (*pptFile)->szPath);
    free(*pptFile);
    *pptFile = NULL;
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public API — directory operations
 * ------------------------------------------------------------------ */

st_error_t file_mkdir(const char *szPath)
{
    st_error_t eResult;
    st_bool_t  bAlreadyExists;

    LOG_TRACE("szPath='%s'", szPath ? szPath : "(null)");

    /* -- [FILE]25. Reject NULL szPath -- */
    if (szPath == NULL)
    {
        LOG_ERROR("szPath is NULL");
        return ST_ERROR;
    }

    /* -- [FILE]26. Delegate to the file_platform_mkdir() backend -- */
    bAlreadyExists = ST_FALSE;
    eResult = file_platform_mkdir(szPath, &bAlreadyExists);
    /* -- [FILE]27. Backend failure -> ST_ERROR -- */
    if (eResult != ST_NO_ERROR)
    {
        LOG_ERROR("file_platform_mkdir('%s') failed", szPath);
        return ST_ERROR;
    }

    LOG_INFO("mkdir '%s' %s",
             szPath, bAlreadyExists ? "(already exists)" : "OK");
    return ST_NO_ERROR;
}

st_error_t file_list_dir(const char   *szPath,
                           st_bool_t    bShowHidden,
                           file_list_fn pfnCallback,
                           void        *pCtx)
{
    void        *pHandle;
    char         szName[ST_MAX_PATH];
    st_bool_t    bFound;
    file_stat_t  tStat;
    char         szFull[ST_MAX_PATH];
    int          iLen;

    LOG_TRACE("szPath='%s' bShowHidden=%d",
              szPath ? szPath : "(null)", (int)bShowHidden);

    /* -- [FILE]28. Reject NULL szPath or pfnCallback -- */
    if (szPath == NULL || pfnCallback == NULL)
    {
        LOG_ERROR("NULL parameter: szPath=%p pfnCallback=%p",
                  (void *)szPath, (void *)(size_t)pfnCallback);
        return ST_ERROR;
    }

    /* -- [FILE]29. Open the directory via the backend; failure -> ST_ERROR -- */
    if (file_platform_dir_open(szPath, &pHandle) != ST_NO_ERROR)
    {
        LOG_ERROR("file_platform_dir_open('%s') failed", szPath);
        return ST_ERROR;
    }

    for (;;)
    {
        /* -- [FILE]30. Fetch the next entry; backend failure -> close + ST_ERROR -- */
        if (file_platform_dir_next(pHandle, szName, sizeof(szName), &bFound)
            != ST_NO_ERROR)
        {
            LOG_ERROR("file_platform_dir_next('%s') failed", szPath);
            file_platform_dir_close(pHandle);
            return ST_ERROR;
        }

        /* -- [FILE]31. End of directory -> break the loop -- */
        if (bFound == ST_FALSE)
        {
            break; /* end of directory */
        }

        /* -- [FILE]32. Hidden entry filtered when bShowHidden==FALSE -- */
        if (bShowHidden == ST_FALSE && szName[0] == '.') continue;

        /* -- [FILE]33. Build the full path; too-long path is skipped -- */
        iLen = snprintf(szFull, sizeof(szFull), "%s/%s", szPath, szName);
        if (iLen < 0 || iLen >= (int)sizeof(szFull))
        {
            LOG_ERROR("path too long: '%s/%s' — skipping", szPath, szName);
            continue;
        }

        /* -- [FILE]34. Stat failure is skipped silently -- */
        if (file_stat(szFull, &tStat) != ST_NO_ERROR)
        {
            continue; /* stat failed — skip silently */
        }

        /* -- [FILE]35. Invoke the callback for each visible entry -- */
        pfnCallback(szFull, szName, &tStat, pCtx);
    }

    /* -- [FILE]36. Close the directory handle on completion -- */
    file_platform_dir_close(pHandle);
    LOG_INFO("list_dir '%s' complete", szPath);
    return ST_NO_ERROR;
}
