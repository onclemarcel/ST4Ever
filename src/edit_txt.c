/*
 * edit_txt.c - Text / source editor view
 *
 * UC8: full implementation.
 *   Line buffer  : heap array of heap strings; realloc on insert.
 *   Rendering    : Direct2D via renderer.h; monospace font;
 *                  gutter + text area; selection highlight; cursor bar.
 *   Input        : navigation, editing, selection, CTRL shortcuts,
 *                  clipboard via gui_clipboard_*().
 *   Save         : CTRL+S writes via file.h; title updated ([*] dirty).
 */

#include "edit_txt.h"
#include "file.h"
#include "trace.h"
#include "gui.h"
#include "renderer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <errno.h>

/* ------------------------------------------------------------------
 * Internal constants
 * ------------------------------------------------------------------ */

#define LINE_ALLOC_INIT  256   /* initial aszLines capacity              */
#define LINE_ALLOC_STEP  256   /* growth step when full                  */
#define GUTTER_PAD       1     /* extra cells of right-padding in gutter */
#define CURSOR_BAR_W     2     /* cursor vertical bar width (px)         */

/* ------------------------------------------------------------------
 * Colours
 * ------------------------------------------------------------------ */

static const renderer_color_t g_clrBg       = RENDERER_COLOR_BLACK;
static const renderer_color_t g_clrCurLine  = { 0.10f, 0.10f, 0.16f, 1.0f };
static const renderer_color_t g_clrGutter   = { 0.08f, 0.08f, 0.12f, 1.0f };
static const renderer_color_t g_clrLineNo   = { 0.45f, 0.45f, 0.55f, 1.0f };
static const renderer_color_t g_clrText     = RENDERER_COLOR_LTGRAY;
static const renderer_color_t g_clrSel      = { 0.20f, 0.35f, 0.70f, 1.0f };
static const renderer_color_t g_clrCursor   = { 0.75f, 0.85f, 1.00f, 1.0f };

/* ------------------------------------------------------------------
 * Module-level state
 * ------------------------------------------------------------------ */

static st_bool_t g_etxt_bBackupEnabled = ST_TRUE;

/* ------------------------------------------------------------------
 * Forward declarations of all static helpers
 * ------------------------------------------------------------------ */

static void     etxt_free_lines(edit_txt_view_t *ptV);
static void     etxt_create_backup(edit_txt_view_t *ptV,
                                    const char      *szSrcPath);
static void     etxt_finalize_backup(edit_txt_view_t *ptV);
static void     etxt_undo_push(edit_txt_view_t *ptV);
static void     etxt_undo_pop(edit_txt_view_t *ptV);
static void     etxt_undo_free_all(edit_txt_view_t *ptV);
static st_error_t etxt_alloc_line_slot(edit_txt_view_t *ptV);
static st_error_t etxt_load(edit_txt_view_t *ptV, const char *szPath);
static st_error_t etxt_save(edit_txt_view_t *ptV);
static void     etxt_update_title(edit_txt_view_t *ptV);
static int      etxt_digits(int iN);
static void     etxt_recalc_gutter(edit_txt_view_t *ptV);
static int      etxt_display_len(const char *szLine, int iByteCol);
static int      etxt_byte_col_from_disp(const char *szLine, int iDisp);
static void     etxt_scroll_to_cursor(edit_txt_view_t *ptV);
static void     etxt_render(edit_txt_view_t *ptV);
static void     etxt_sel_order(const edit_txt_view_t *ptV,
                                edit_pos_t *ptStart,
                                edit_pos_t *ptEnd);
static st_bool_t etxt_has_sel(const edit_txt_view_t *ptV);
static void     etxt_sel_clear(edit_txt_view_t *ptV);
static void     etxt_sel_set_anchor(edit_txt_view_t *ptV);
static st_error_t etxt_del_sel(edit_txt_view_t *ptV);
static st_error_t etxt_copy_sel(edit_txt_view_t *ptV);
static st_error_t etxt_paste(edit_txt_view_t *ptV);
static st_error_t etxt_insert_char(edit_txt_view_t *ptV, char c);
static st_error_t etxt_insert_newline(edit_txt_view_t *ptV);
static st_error_t etxt_del_back(edit_txt_view_t *ptV);
static st_error_t etxt_del_fwd(edit_txt_view_t *ptV);
static void     etxt_move_word_left(edit_txt_view_t *ptV);
static void     etxt_move_word_right(edit_txt_view_t *ptV);
static void     etxt_clamp_col(edit_txt_view_t *ptV);
static void     etxt_handle_key(edit_txt_view_t *ptV,
                                 gui_key_t        eKey,
                                 char             cChar,
                                 st_u8_t          uiMods);
static void     etxt_event_callback(gui_window_t  hWnd,
                                     gui_event_t  *ptEvent,
                                     void         *pCtx);

/* ------------------------------------------------------------------
 * Line buffer helpers
 * ------------------------------------------------------------------ */

/*
 * etxt_free_lines() - release every line buffer and the aszLines
 *                     array itself, resetting the view to an empty
 *                     (unallocated) line buffer.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose line buffer is freed
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_load() - frees a partially-built buffer on load failure
 * - edit_txt_open() - frees the buffer if gui_open_window() fails
 * - edit_txt_close() - frees the buffer when the view is closed
 *
 */
static void etxt_free_lines(edit_txt_view_t *ptV)
{
    int i;

    /* -- [EDIT_TXT]1. GUARD: aszLines NULL -> return (no-op) -- */
    if (ptV->aszLines == NULL) return;
    /* -- [EDIT_TXT]2. STEP: free every line buffer then the array itself, reset count/alloc to 0 -- */
    for (i = 0; i < ptV->iLineCount; i++)
        free(ptV->aszLines[i]);
    free(ptV->aszLines);
    ptV->aszLines    = NULL;
    ptV->iLineCount  = 0;
    ptV->iLineAlloc  = 0;
}

/* ------------------------------------------------------------------
 * Undo ring buffer
 * ------------------------------------------------------------------ */

/*
 * etxt_undo_push() - deep-copy the current line buffer into the next
 *                    undo ring slot (overwriting the oldest slot once
 *                    the ring is full). Consecutive printable-char
 *                    inserts are grouped by the caller, which skips
 *                    this call while bUndoGroupInsert is already
 *                    ST_TRUE.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose current buffer is snapshotted
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - before any edit operation that should be
 *   undoable (cut/paste/enter/tab/backspace/delete/first char of an
 *   insert run)
 *
 */
static void etxt_undo_push(edit_txt_view_t *ptV)
{
    int    iSlot;
    int    i;
    char **aszCopy;

    iSlot = ptV->iUndoHead;

    /* Overwrite oldest entry when ring is full */
    /* -- [EDIT_TXT]3. STEP: ring full -> free the oldest slot's lines before overwrite -- */
    if (ptV->iUndoCount == EDIT_TXT_UNDO_LEVELS)
    {
        if (ptV->aUndo[iSlot].aszLines != NULL)
        {
            for (i = 0; i < ptV->aUndo[iSlot].iLineCount; i++)
                free(ptV->aUndo[iSlot].aszLines[i]);
            free(ptV->aUndo[iSlot].aszLines);
            ptV->aUndo[iSlot].aszLines = NULL;
        }
    }
    /* -- [EDIT_TXT]4. STEP: ring not full -> increment iUndoCount -- */
    else
    {
        ptV->iUndoCount++;
    }

    /* -- [EDIT_TXT]5. STEP: allocate the snapshot array for this undo slot -- */
    aszCopy = (char **)malloc((size_t)ptV->iLineCount * sizeof(char *));
    /* -- [EDIT_TXT]6. GUARD: malloc failure for the snapshot array -> log, rollback count, return -- */
    if (aszCopy == NULL)
    {
        LOG_ERROR("malloc failed for undo snapshot");
        ptV->iUndoCount--;
        return;
    }

    for (i = 0; i < ptV->iLineCount; i++)
    {
        size_t uiLen  = strlen(ptV->aszLines[i]);
        aszCopy[i]    = (char *)malloc(uiLen + 1);
        /* -- [EDIT_TXT]7. GUARD: malloc failure for one line -> free partial copy, rollback, return -- */
        if (aszCopy[i] == NULL)
        {
            int j;
            LOG_ERROR("malloc failed for undo line %d", i);
            for (j = 0; j < i; j++) free(aszCopy[j]);
            free(aszCopy);
            ptV->iUndoCount--;
            return;
        }
        memcpy(aszCopy[i], ptV->aszLines[i], uiLen + 1);
    }

    /* -- [EDIT_TXT]8. STEP: deep-copy all lines into the new slot and advance iUndoHead -- */
    ptV->aUndo[iSlot].aszLines   = aszCopy;
    ptV->aUndo[iSlot].iLineCount = ptV->iLineCount;
    ptV->aUndo[iSlot].tCursor    = ptV->tCursor;
    ptV->iUndoHead = (iSlot + 1) % EDIT_TXT_UNDO_LEVELS;
}

/*
 * etxt_undo_pop() - restore the most recent undo snapshot as the
 *                   live buffer, freeing what was live before, and
 *                   clear the current selection/dirty state.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose buffer is restored from the undo ring
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on CTRL+Z
 *
 */
static void etxt_undo_pop(edit_txt_view_t *ptV)
{
    int iSlot;
    int i;

    /* -- [EDIT_TXT]9. GUARD: iUndoCount==0 -> return (nothing to undo) -- */
    if (ptV->iUndoCount == 0) return;

    iSlot = (ptV->iUndoHead - 1 + EDIT_TXT_UNDO_LEVELS)
            % EDIT_TXT_UNDO_LEVELS;

    /* Free the live buffer */
    /* -- [EDIT_TXT]10. STEP: free the live buffer, then transfer snapshot ownership to it -- */
    for (i = 0; i < ptV->iLineCount; i++)
        free(ptV->aszLines[i]);
    free(ptV->aszLines);

    /* Transfer snapshot ownership to live buffer */
    ptV->aszLines   = ptV->aUndo[iSlot].aszLines;
    ptV->iLineCount = ptV->aUndo[iSlot].iLineCount;
    ptV->iLineAlloc = ptV->aUndo[iSlot].iLineCount;
    ptV->tCursor    = ptV->aUndo[iSlot].tCursor;

    /* -- [EDIT_TXT]11. STEP: clear consumed slot, decrement count, clear selection/dirty state -- */
    ptV->aUndo[iSlot].aszLines   = NULL;
    ptV->aUndo[iSlot].iLineCount = 0;
    ptV->iUndoHead  = iSlot;
    ptV->iUndoCount--;

    ptV->iSelAnchorLine   = -1;
    ptV->bUndoGroupInsert = ST_FALSE;
    ptV->bDirty           = ST_TRUE;
}

/*
 * etxt_undo_free_all() - release every occupied slot of the undo
 *                        ring and reset its head/count indices.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose undo ring is released
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - edit_txt_close() - releases the ring when the view is closed
 *
 */
static void etxt_undo_free_all(edit_txt_view_t *ptV)
{
    int i;
    int j;

    /* -- [EDIT_TXT]12. STEP: free every occupied undo slot and reset ring indices -- */
    for (i = 0; i < EDIT_TXT_UNDO_LEVELS; i++)
    {
        if (ptV->aUndo[i].aszLines != NULL)
        {
            for (j = 0; j < ptV->aUndo[i].iLineCount; j++)
                free(ptV->aUndo[i].aszLines[j]);
            free(ptV->aUndo[i].aszLines);
            ptV->aUndo[i].aszLines = NULL;
        }
    }
    ptV->iUndoHead  = 0;
    ptV->iUndoCount = 0;
}

/*
 * etxt_alloc_line_slot() - grow the aszLines array by
 *                          LINE_ALLOC_STEP slots if it is full;
 *                          a no-op when room already remains.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose aszLines array is grown if needed
 *
 * Returns:
 *   ST_NO_ERROR  room already available, or the array was grown
 *   ST_ERROR     realloc() failed
 *
 * This helper is currently called by:
 * - etxt_load() - before appending each split line while loading
 * - etxt_insert_newline() - before inserting the new split line
 *
 */
static st_error_t etxt_alloc_line_slot(edit_txt_view_t *ptV)
{
    char **aszNew;
    int    iNewAlloc;

    /* -- [EDIT_TXT]13. GUARD: iLineCount < iLineAlloc -> already room, return ST_NO_ERROR -- */
    if (ptV->iLineCount < ptV->iLineAlloc) return ST_NO_ERROR;

    iNewAlloc = ptV->iLineAlloc + LINE_ALLOC_STEP;
    aszNew    = (char **)realloc(ptV->aszLines,
                                  (size_t)iNewAlloc * sizeof(char *));
    /* -- [EDIT_TXT]14. GUARD: realloc failure -> return ST_ERROR -- */
    if (aszNew == NULL)
    {
        LOG_ERROR("realloc failed for aszLines (%d slots)", iNewAlloc);
        return ST_ERROR;
    }
    ptV->aszLines   = aszNew;
    ptV->iLineAlloc = iNewAlloc;
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * File load / save
 * ------------------------------------------------------------------ */

/*
 * etxt_load() - read szPath into a freshly allocated aszLines array,
 *               splitting on LF (stripping a preceding CR) and
 *               synthesizing a single empty line for an empty file.
 *               Creates a timestamped backup of szPath first (via
 *               etxt_create_backup()) when backups are enabled.
 *
 * Parameters:
 *   ptV    [IN/OUT] : view whose aszLines/iLineCount/iLineAlloc are
 *                      populated
 *   szPath [IN]     : path of the file to load
 *
 * Returns:
 *   ST_NO_ERROR  the file was loaded (or synthesized empty)
 *   ST_ERROR     file_stat()/file_open()/file_read() failed, the
 *                path does not exist, or an allocation failed
 *
 * This helper is currently called by:
 * - edit_txt_open() - loads the file being opened
 *
 */
static st_error_t etxt_load(edit_txt_view_t *ptV, const char *szPath)
{
    file_t    *ptFile   = NULL;
    char      *szBuf    = NULL;
    char      *szEmpty  = NULL;
    size_t     uiBufSz  = 0;
    size_t     uiRead   = 0;
    char      *p;
    char      *pLine;
    char      *szDup;
    file_stat_t tStat;
    st_error_t  eRet    = ST_ERROR;

    /* Determine file size for single-allocation read */
    memset(&tStat, 0, sizeof(tStat));
    /* -- [EDIT_TXT]15. GUARD: file_stat failure -> return ST_ERROR -- */
    if (file_stat(szPath, &tStat) != ST_NO_ERROR)
    {
        LOG_ERROR("file_stat failed for '%s'", szPath);
        goto done;
    }
    /* -- [EDIT_TXT]139. GUARD: path does not exist -> return ST_ERROR -- */
    if (tStat.bExists == ST_FALSE)
    {
        LOG_ERROR("file does not exist: '%s'", szPath);
        goto done;
    }
    uiBufSz = (size_t)tStat.uiSize;

    /* Create timestamped backup before touching the file */
    /* -- [EDIT_TXT]16. STEP: create a timestamped backup before touching the file -- */
    etxt_create_backup(ptV, szPath);

    /* Allocate initial line array */
    ptV->aszLines   = (char **)malloc(LINE_ALLOC_INIT * sizeof(char *));
    ptV->iLineAlloc = LINE_ALLOC_INIT;
    ptV->iLineCount = 0;
    /* -- [EDIT_TXT]17. GUARD: malloc failure for the aszLines array -> return ST_ERROR -- */
    if (ptV->aszLines == NULL)
    {
        LOG_ERROR("malloc failed for aszLines");
        goto done;
    }

    /* -- [EDIT_TXT]18. DISPATCH BRANCH: uiBufSz==0 -> synthesize one empty line, return success -- */
    if (uiBufSz == 0)
    {
        /* Empty file: one empty line */
        szEmpty = (char *)malloc(1);
        if (szEmpty == NULL) { LOG_ERROR("malloc failed"); goto done; }
        szEmpty[0] = '\0';
        ptV->aszLines[0] = szEmpty;
        ptV->iLineCount  = 1;
        eRet = ST_NO_ERROR;
        goto done;
    }

    szBuf = (char *)malloc(uiBufSz + 1);
    /* -- [EDIT_TXT]19. GUARD: malloc failure for the file buffer -> return ST_ERROR -- */
    if (szBuf == NULL)
    {
        LOG_ERROR("malloc failed for file buffer (%zu bytes)", uiBufSz);
        goto done;
    }

    /* -- [EDIT_TXT]20. GUARD: file_open failure -> return ST_ERROR -- */
    if (file_open(szPath, FILE_MODE_READ, &ptFile) != ST_NO_ERROR)
    {
        LOG_ERROR("file_open failed for '%s'", szPath);
        goto done;
    }
    /* -- [EDIT_TXT]21. GUARD: file_read failure -> return ST_ERROR -- */
    if (file_read(ptFile, szBuf, uiBufSz, &uiRead)
        != ST_NO_ERROR)
    {
        LOG_ERROR("file_read failed for '%s'", szPath);
        goto done;
    }
    szBuf[uiRead] = '\0';
    file_close(&ptFile);

    /* Split by newlines into aszLines.
     *
     * BUG FIX: for LF-only files (no \r before \n), the else branch
     * sets *p = '\0' to null-terminate the line for strlen().  Then
     * the original "if (*p == '\0') break" would fire immediately,
     * leaving only the first line.  We save the original character
     * (bEndOfBuf) before any modification to distinguish a real end-
     * of-buffer '\0' from a '\n' that was replaced in-place.
     */
    /* -- [EDIT_TXT]22. STEP: split into lines on LF; bEndOfBuf distinguishes EOF from in-place NUL -- */
    pLine = szBuf;
    for (p = szBuf; ; p++)
    {
        if (*p == '\n' || *p == '\0')
        {
            int       iLen;
            st_bool_t bEndOfBuf = (*p == '\0');

            /* Strip trailing \r, or null-terminate at \n */
            if (p > pLine && *(p - 1) == '\r')
                *(p - 1) = '\0';
            else
                *p = '\0';

            iLen = (int)strlen(pLine);
            /* -- [EDIT_TXT]23. GUARD: line longer than EDIT_TXT_MAX_LINE_LEN-1 -> truncate -- */
            if (iLen > EDIT_TXT_MAX_LINE_LEN - 1)
            {
                iLen = EDIT_TXT_MAX_LINE_LEN - 1;
                pLine[iLen] = '\0';
            }

            /* -- [EDIT_TXT]24. GUARD: etxt_alloc_line_slot failure mid-split -> return ST_ERROR -- */
            if (etxt_alloc_line_slot(ptV) != ST_NO_ERROR) goto done;

            szDup = (char *)malloc((size_t)iLen + 1);
            /* -- [EDIT_TXT]25. GUARD: malloc failure duplicating a split line -> return ST_ERROR -- */
            if (szDup == NULL) { LOG_ERROR("malloc failed"); goto done; }
            memcpy(szDup, pLine, (size_t)iLen + 1);
            ptV->aszLines[ptV->iLineCount++] = szDup;

            if (bEndOfBuf) break;
            pLine = p + 1;
        }
    }

    /* Guarantee at least one line */
    /* -- [EDIT_TXT]26. GUARD: zero lines produced (defensive) -> synthesize a single empty line -- */
    if (ptV->iLineCount == 0)
    {
        szEmpty = (char *)malloc(1);
        if (szEmpty == NULL) { LOG_ERROR("malloc failed"); goto done; }
        szEmpty[0] = '\0';
        ptV->aszLines[0] = szEmpty;
        ptV->iLineCount  = 1;
    }

    eRet = ST_NO_ERROR;

done:
    if (ptFile != NULL) file_close(&ptFile);
    free(szBuf);
    /* -- [EDIT_TXT]27. RESULT: on failure, free the partially-built line array before returning -- */
    if (eRet != ST_NO_ERROR)
    {
        etxt_free_lines(ptV);
    }
    return eRet;
}

/*
 * etxt_save() - write every line of ptV->aszLines to ptV->szPath,
 *               one '\n' between consecutive lines (none after the
 *               last), and clear the dirty flag on success.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose buffer is written to disk; bDirty is
 *                  cleared on success
 *
 * Returns:
 *   ST_NO_ERROR  the file was written
 *   ST_ERROR     file_open(WRITE) or file_write() failed
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on CTRL+S, only when the buffer is dirty
 *
 */
static st_error_t etxt_save(edit_txt_view_t *ptV)
{
    file_t    *ptFile = NULL;
    int        i;
    size_t     uiLen;
    st_error_t eRet  = ST_ERROR;

    /* -- [EDIT_TXT]28. GUARD: file_open(WRITE) failure -> return ST_ERROR -- */
    if (file_open(ptV->szPath, FILE_MODE_WRITE, &ptFile) != ST_NO_ERROR)
    {
        LOG_ERROR("file_open(WRITE) failed for '%s'", ptV->szPath);
        return ST_ERROR;
    }

    for (i = 0; i < ptV->iLineCount; i++)
    {
        uiLen = strlen(ptV->aszLines[i]);
        if (uiLen > 0)
        {
            /* -- [EDIT_TXT]29. GUARD: file_write failure for a line body -> return ST_ERROR -- */
            if (file_write(ptFile, ptV->aszLines[i], uiLen)
                != ST_NO_ERROR)
            {
                LOG_ERROR("file_write failed at line %d", i);
                goto done;
            }
        }
        /* Write newline after every line except the last */
        /* -- [EDIT_TXT]30. STEP: write '\n' after every line except the last -- */
        if (i < ptV->iLineCount - 1)
        {
            if (file_write(ptFile, "\n", 1) != ST_NO_ERROR)
            {
                LOG_ERROR("file_write newline failed at line %d", i);
                goto done;
            }
        }
    }

    /* -- [EDIT_TXT]31. RESULT: clear bDirty and log the saved line count on success -- */
    ptV->bDirty = ST_FALSE;
    eRet = ST_NO_ERROR;
    LOG_INFO("saved '%s' (%d lines)", ptV->szPath, ptV->iLineCount);

done:
    file_close(&ptFile);
    return eRet;
}

/* ------------------------------------------------------------------
 * Backup helpers
 * ------------------------------------------------------------------ */

/*
 * etxt_create_backup() - copy szSrcPath to a timestamped
 *                        "<szSrcPath>_YYYYMMDD_HHMMSS.bak" file
 *                        before editing begins, storing the backup
 *                        path in ptV->szBackupPath (left empty on
 *                        any failure or skip condition). Uses raw
 *                        fopen()/fread() to avoid a dependency on
 *                        the file_t lifecycle.
 *
 * Parameters:
 *   ptV       [IN/OUT] : view whose szBackupPath is set
 *   szSrcPath [IN]     : path of the file to back up (NULL skips)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_load() - creates the backup before the file is loaded
 *
 */
static void etxt_create_backup(edit_txt_view_t *ptV,
                                const char      *szSrcPath)
{
    time_t      tNow;
    struct tm  *ptTm;
    char        szTimestamp[32];
    FILE       *pSrc;
    FILE       *pDst;
    char        aBuf[4096];
    size_t      uiGot;

    ptV->szBackupPath[0] = '\0';
    /* -- [EDIT_TXT]32. GUARD: backup disabled or NULL szSrcPath -> skip (szBackupPath stays empty) -- */
    if (!g_etxt_bBackupEnabled)   return;
    if (szSrcPath == NULL)        return;

    /* -- [EDIT_TXT]33. STEP: build the timestamped backup path from localtime -- */
    tNow = time(NULL);
    ptTm = localtime(&tNow);
    /* -- [EDIT_TXT]34. GUARD: localtime failure -> skip backup -- */
    if (ptTm == NULL)
    {
        fprintf(stderr, "edit backup: localtime failed\n");
        return;
    }
    strftime(szTimestamp, sizeof(szTimestamp), "%Y%m%d_%H%M%S", ptTm);

    /* "<original_path>_YYYYMMDD_HHMMSS.bak" */
    snprintf(ptV->szBackupPath, sizeof(ptV->szBackupPath),
             "%s_%s.bak", szSrcPath, szTimestamp);

    /* -- [EDIT_TXT]35. GUARD: source file not openable (new/unsaved file) -> skip, no backup -- */
    pSrc = fopen(szSrcPath, "rb");
    if (pSrc == NULL)
    {
        /* New (not yet saved) file — no backup needed */
        ptV->szBackupPath[0] = '\0';
        return;
    }

    /* -- [EDIT_TXT]36. GUARD: backup file cannot be created -> log error, skip -- */
    pDst = fopen(ptV->szBackupPath, "wb");
    if (pDst == NULL)
    {
        LOG_ERROR("backup: cannot create '%s': %s",
                  ptV->szBackupPath, strerror(errno));
        fclose(pSrc);
        ptV->szBackupPath[0] = '\0';
        return;
    }

    /* -- [EDIT_TXT]37. STEP: stream-copy source into backup -- */
    while ((uiGot = fread(aBuf, 1, sizeof(aBuf), pSrc)) > 0)
        fwrite(aBuf, 1, uiGot, pDst);

    fclose(pSrc);
    fclose(pDst);
    LOG_INFO("backup created: '%s'", ptV->szBackupPath);
}

/*
 * etxt_finalize_backup() - compare the current on-disk file against
 *                          ptV->szBackupPath and delete the backup
 *                          when they are byte-for-byte identical
 *                          (nothing was ever persisted during this
 *                          edit session); otherwise the backup is
 *                          kept. A no-op when szBackupPath is empty.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose backup is finalized; szBackupPath is
 *                  cleared afterwards
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_event_callback() - on GUI_EVT_CLOSE, before releasing the
 *   renderer
 *
 */
static void etxt_finalize_backup(edit_txt_view_t *ptV)
{
    FILE   *pFile;
    FILE   *pBak;
    char    aBufFile[4096];
    char    aBufBak[4096];
    size_t  uiGotF;
    size_t  uiGotB;
    int     bSame;

    /* -- [EDIT_TXT]38. GUARD: szBackupPath empty -> nothing to finalize -- */
    if (ptV->szBackupPath[0] == '\0') return;

    pFile = fopen(ptV->szPath,       "rb");
    pBak  = fopen(ptV->szBackupPath, "rb");

    /* -- [EDIT_TXT]39. GUARD: file cannot be reopened for comparison -> keep backup for safety -- */
    if (pFile == NULL || pBak == NULL)
    {
        /* Cannot compare — keep backup for safety */
        if (pFile) fclose(pFile);
        if (pBak)  fclose(pBak);
        return;
    }

    /* -- [EDIT_TXT]40. STEP: byte-for-byte compare current file against backup -- */
    bSame = 1;
    for (;;)
    {
        uiGotF = fread(aBufFile, 1, sizeof(aBufFile), pFile);
        uiGotB = fread(aBufBak,  1, sizeof(aBufBak),  pBak);
        if (uiGotF != uiGotB
         || (uiGotF > 0 && memcmp(aBufFile, aBufBak, uiGotF) != 0))
        {
            bSame = 0;
            break;
        }
        if (uiGotF == 0) break;   /* simultaneous EOF */
    }
    fclose(pFile);
    fclose(pBak);

    /* -- [EDIT_TXT]41. DISPATCH BRANCH: identical -> remove backup -- */
    if (bSame)
    {
        remove(ptV->szBackupPath);
        LOG_INFO("backup removed (file unchanged): '%s'",
                 ptV->szBackupPath);
    }
    /* -- [EDIT_TXT]42. DISPATCH BRANCH: different -> keep backup -- */
    else
    {
        LOG_INFO("backup kept (file was modified): '%s'",
                 ptV->szBackupPath);
    }
    ptV->szBackupPath[0] = '\0';
}

/* ------------------------------------------------------------------
 * Title and layout
 * ------------------------------------------------------------------ */

/*
 * etxt_update_title() - rebuild the window title from szPath's
 *                       basename, appending " [*]" while the buffer
 *                       is dirty, and apply it via gui_set_title().
 *
 * Parameters:
 *   ptV [IN] : view whose hWnd/szPath/bDirty drive the title
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - after CTRL+S and after every handled key
 * - etxt_event_callback() - on every GUI_EVT_PAINT once a renderer
 *   exists
 *
 */
static void etxt_update_title(edit_txt_view_t *ptV)
{
    char szTitle[ST_MAX_PATH + 64];
    const char *szBase;
    const char *p;

    /* -- [EDIT_TXT]43. STEP: extract basename and append [*] when dirty, then set the window title -- */
    /* Basename extraction */
    szBase = ptV->szPath;
    for (p = ptV->szPath; *p; p++)
    {
        if (*p == '/' || *p == '\\')
            szBase = p + 1;
    }

    snprintf(szTitle, sizeof(szTitle),
             "ST4Ever - Edit: %s%s",
             szBase,
             ptV->bDirty ? " [*]" : "");
    gui_set_title(ptV->hWnd, szTitle);
}

/*
 * etxt_digits() - count the base-10 digits of iN (at least 1).
 *
 * Parameters:
 *   iN [IN] : value whose digit count is computed
 *
 * Returns:
 *   the number of base-10 digits in iN
 *
 * This helper is currently called by:
 * - etxt_recalc_gutter() - sizes the gutter from the line count
 * - etxt_render() - sizes each row's right-aligned line number
 *
 */
static int etxt_digits(int iN)
{
    int iD = 1;
    while (iN >= 10) { iN /= 10; iD++; }
    return iD;
}

/*
 * etxt_recalc_gutter() - recompute ptV->iGutterW from the current
 *                        line count's digit width plus GUTTER_PAD,
 *                        in cells of ptV->iCellW.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose iGutterW is recomputed
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - after any operation that can change the
 *   line count (cut/paste/enter/backspace/delete/undo/insert)
 * - etxt_event_callback() - once, right after the renderer/font
 *   metrics are created on the first GUI_EVT_PAINT
 *
 */
static void etxt_recalc_gutter(edit_txt_view_t *ptV)
{
    /* -- [EDIT_TXT]44. STEP: compute gutter width from digit count plus padding -- */
    ptV->iGutterW = (etxt_digits(ptV->iLineCount) + GUTTER_PAD)
                    * ptV->iCellW;
}

/* ------------------------------------------------------------------
 * Display-column helpers (tab expansion)
 * ------------------------------------------------------------------ */

/*
 * etxt_display_len() - convert a byte column into its display
 *                      column, expanding every '\t' up to iByteCol
 *                      to its next EDIT_TXT_TAB_WIDTH tab stop.
 *
 * Parameters:
 *   szLine   [IN] : line whose bytes up to iByteCol are scanned
 *   iByteCol [IN] : byte column to convert (bytes beyond it, if
 *                   any, are not scanned)
 *
 * Returns:
 *   the display column corresponding to byte column iByteCol
 *
 * This helper is currently called by:
 * - etxt_scroll_to_cursor() - converts the cursor's byte column for
 *   horizontal-scroll clamping
 * - etxt_render() - converts selection/cursor byte columns to
 *   display columns for painting
 *
 */
static int etxt_display_len(const char *szLine, int iByteCol)
{
    int iDisp = 0;
    int i;

    for (i = 0; i < iByteCol && szLine[i] != '\0'; i++)
    {
        /* -- [EDIT_TXT]45. DISPATCH BRANCH: tab character advances to next tab stop -- */
        if (szLine[i] == '\t')
            iDisp = (iDisp / EDIT_TXT_TAB_WIDTH + 1) * EDIT_TXT_TAB_WIDTH;
        /* -- [EDIT_TXT]46. DISPATCH BRANCH: non-tab character advances by one column -- */
        else
            iDisp++;
    }
    return iDisp;
}

/*
 * etxt_byte_col_from_disp() - convert a display column back into
 *                             the closest byte column in szLine,
 *                             expanding '\t' the same way as
 *                             etxt_display_len().
 *
 * Parameters:
 *   szLine [IN] : line being scanned
 *   iDisp  [IN] : display column to convert
 *
 * Returns:
 *   the byte column whose display column is closest to (without
 *   overshooting) iDisp
 *
 * This helper is currently called by:
 * - etxt_handle_click() - converts a clicked pixel's display column
 *   into the byte column the cursor is placed at
 *
 */
static int etxt_byte_col_from_disp(const char *szLine, int iDisp)
{
    int iCurDisp = 0;
    int i        = 0;
    int iNext;

    while (szLine[i] != '\0')
    {
        if (iCurDisp >= iDisp) break;
        /* -- [EDIT_TXT]47. DISPATCH BRANCH: tab's next stop computed the same way as display_len -- */
        if (szLine[i] == '\t')
            iNext = (iCurDisp / EDIT_TXT_TAB_WIDTH + 1) * EDIT_TXT_TAB_WIDTH;
        else
            iNext = iCurDisp + 1;
        /* -- [EDIT_TXT]48. GUARD: stop when the next stop would overshoot the requested display column -- */
        if (iNext > iDisp) break;
        iCurDisp = iNext;
        i++;
    }
    return i;
}

/* ------------------------------------------------------------------
 * Scroll
 * ------------------------------------------------------------------ */

/*
 * etxt_scroll_to_cursor() - clamp iScrollLine/iScrollCol so the
 *                           cursor's current line and display
 *                           column stay within the visible window.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose iScrollLine/iScrollCol are adjusted
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - after CTRL+letter shortcuts and after every
 *   other handled key
 *
 */
static void etxt_scroll_to_cursor(edit_txt_view_t *ptV)
{
    int iVisRows;
    int iVisCols;
    int iCurDisp;

    /* -- [EDIT_TXT]49. STEP: compute visible rows/cols from cell size and clamp to >=1 -- */
    iVisRows = (ptV->iCellH > 0) ? ptV->iWndHeight / ptV->iCellH : 1;
    iVisCols = (ptV->iCellW > 0)
               ? (ptV->iWndWidth - ptV->iGutterW) / ptV->iCellW : 1;
    if (iVisRows < 1) iVisRows = 1;
    if (iVisCols < 1) iVisCols = 1;

    /* Vertical */
    /* -- [EDIT_TXT]50. DISPATCH BRANCH: cursor above/below the visible window scrolls vertically -- */
    if (ptV->tCursor.iLine < ptV->iScrollLine)
        ptV->iScrollLine = ptV->tCursor.iLine;
    if (ptV->tCursor.iLine >= ptV->iScrollLine + iVisRows)
        ptV->iScrollLine = ptV->tCursor.iLine - iVisRows + 1;

    /* Horizontal */
    iCurDisp = etxt_display_len(
        ptV->aszLines[ptV->tCursor.iLine], ptV->tCursor.iCol);
    /* -- [EDIT_TXT]51. DISPATCH BRANCH: cursor left/right of visible area scrolls horizontally -- */
    if (iCurDisp < ptV->iScrollCol)
        ptV->iScrollCol = iCurDisp;
    if (iCurDisp >= ptV->iScrollCol + iVisCols)
        ptV->iScrollCol = iCurDisp - iVisCols + 1;
}

/* ------------------------------------------------------------------
 * Rendering
 * ------------------------------------------------------------------ */

/*
 * etxt_render() - paint one frame of the text view: gutter
 *                 background, current-line highlight, selection
 *                 highlight, line numbers, tab-expanded visible
 *                 text and the cursor bar, for every visible row.
 *
 * Parameters:
 *   ptV [IN] : view to paint; a no-op while hRenderer is NULL
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_event_callback() - on every GUI_EVT_PAINT
 *
 */
static void etxt_render(edit_txt_view_t *ptV)
{
    int    iVisRows;
    int    iRow;
    int    iLine;
    float  fY;
    float  fX;
    char   szExpanded[EDIT_TXT_MAX_LINE_LEN * EDIT_TXT_TAB_WIDTH + 1];
    char   szLineNo[16];
    int    iExpLen;
    int    iGutDigits;
    renderer_rect_t tRect;

    /* -- [EDIT_TXT]52. GUARD: hRenderer NULL -> nothing to draw -- */
    if (ptV->hRenderer == NULL) return;

    iVisRows   = (ptV->iCellH > 0) ? ptV->iWndHeight / ptV->iCellH : 1;
    iGutDigits = etxt_digits(ptV->iLineCount);

    renderer_begin_draw(ptV->hRenderer, &g_clrBg);

    /* Gutter background covers the full-height paint below */

    /* Gutter background */
    /* -- [EDIT_TXT]53. STEP: paint the gutter background for the full window height -- */
    tRect.fX = 0.0f;
    tRect.fY = 0.0f;
    tRect.fW = (float)ptV->iGutterW;
    tRect.fH = (float)ptV->iWndHeight;
    renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrGutter);

    for (iRow = 0; iRow < iVisRows; iRow++)
    {
        edit_pos_t tSelStart;
        edit_pos_t tSelEnd;
        st_bool_t  bHasSel;
        int        iSelStartDisp;
        int        iSelEndDisp;

        iLine = ptV->iScrollLine + iRow;
        if (iLine >= ptV->iLineCount) break;
        fY = (float)(iRow * ptV->iCellH);

        /* Current-line highlight */
        /* -- [EDIT_TXT]54. STEP: paint current-line highlight band -- */
        if (iLine == ptV->tCursor.iLine)
        {
            tRect.fX = (float)ptV->iGutterW;
            tRect.fY = fY;
            tRect.fW = (float)(ptV->iWndWidth - ptV->iGutterW);
            tRect.fH = (float)ptV->iCellH;
            renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrCurLine);
        }

        /* Selection on this line */
        /* -- [EDIT_TXT]55. STEP: paint the selection highlight band for lines within the ordered range -- */
        bHasSel = etxt_has_sel(ptV);
        if (bHasSel)
        {
            etxt_sel_order(ptV, &tSelStart, &tSelEnd);
            if (iLine >= tSelStart.iLine && iLine <= tSelEnd.iLine)
            {
                const char *szL = ptV->aszLines[iLine];
                int iLineLen    = (int)strlen(szL);
                int iS, iE;

                iS = (iLine == tSelStart.iLine)
                     ? tSelStart.iCol : 0;
                iE = (iLine == tSelEnd.iLine)
                     ? tSelEnd.iCol   : iLineLen;

                iSelStartDisp = etxt_display_len(szL, iS)
                                - ptV->iScrollCol;
                iSelEndDisp   = etxt_display_len(szL, iE)
                                - ptV->iScrollCol;

                /* Extend to end of line for multi-line selection */
                /* -- [EDIT_TXT]56. DISPATCH BRANCH: multi-line selection extends the highlight to end-of-line -- */
                if (iLine < tSelEnd.iLine)
                {
                    int iTot = etxt_display_len(szL, iLineLen);
                    iSelEndDisp = (iTot - ptV->iScrollCol) + 1;
                }

                if (iSelEndDisp > iSelStartDisp)
                {
                    float fSx = (float)(ptV->iGutterW
                                 + iSelStartDisp * ptV->iCellW);
                    float fSw = (float)((iSelEndDisp - iSelStartDisp)
                                         * ptV->iCellW);
                    if (fSx < (float)ptV->iGutterW)
                    {
                        fSw -= ((float)ptV->iGutterW - fSx);
                        fSx  = (float)ptV->iGutterW;
                    }
                    if (fSw > 0.0f)
                    {
                        tRect.fX = fSx;
                        tRect.fY = fY;
                        tRect.fW = fSw;
                        tRect.fH = (float)ptV->iCellH;
                        renderer_fill_rect(ptV->hRenderer, &tRect,
                                           &g_clrSel);
                    }
                }
            }
        }

        /* Line number */
        /* -- [EDIT_TXT]57. STEP: draw the right-aligned line number in the gutter -- */
        snprintf(szLineNo, sizeof(szLineNo),
                 "%*d", iGutDigits, iLine + 1);
        tRect.fX = 0.0f;
        tRect.fY = fY;
        tRect.fW = (float)(ptV->iGutterW - ptV->iCellW / 2);
        tRect.fH = (float)ptV->iCellH;
        renderer_draw_text(ptV->hRenderer, szLineNo, &tRect,
                           &g_clrLineNo, RENDERER_FONT_MONO,
                           RENDERER_ALIGN_RIGHT);

        /* Text — expand tabs, clip to iScrollCol */
        {
            const char *szL  = ptV->aszLines[iLine];
            int         iInB = 0;
            int         iInD = 0;
            int         iOutD = 0;
            int         iBufPos = 0;
            int         iLenL;

            iLenL = (int)strlen(szL);
            /* Build visible portion starting at iScrollCol */
            /* -- [EDIT_TXT]58. STEP: expand tabs and clip to iScrollCol to build the visible text buffer -- */
            while (szL[iInB] != '\0' && iBufPos < (int)sizeof(szExpanded) - 1)
            {
                int iAdvD;
                if (szL[iInB] == '\t')
                    iAdvD = (iInD / EDIT_TXT_TAB_WIDTH + 1)
                            * EDIT_TXT_TAB_WIDTH - iInD;
                else
                    iAdvD = 1;

                if (iInD + iAdvD > ptV->iScrollCol)
                {
                    /* Partially or fully visible */
                    int iStartD = (iInD < ptV->iScrollCol)
                                   ? ptV->iScrollCol - iInD : 0;
                    int k;
                    for (k = iStartD; k < iAdvD; k++)
                    {
                        if (iBufPos < (int)sizeof(szExpanded) - 1)
                            szExpanded[iBufPos++] = ' ';
                    }
                }
                iInD += iAdvD;
                if (szL[iInB] != '\t' && iInD > ptV->iScrollCol)
                {
                    /* Was a non-tab: replace the last ' ' with actual char */
                    if (iBufPos > 0)
                        szExpanded[iBufPos - 1] = szL[iInB];
                }
                iInB++;
                (void)iLenL; /* suppress unused warning */
            }
            szExpanded[iBufPos] = '\0';
            iExpLen = iBufPos;
            (void)iOutD; /* suppress unused warning */
        }

        /* -- [EDIT_TXT]59. STEP: draw the visible text for the row -- */
        if (iExpLen > 0)
        {
            fX = (float)ptV->iGutterW;
            tRect.fX = fX;
            tRect.fY = fY;
            tRect.fW = (float)(ptV->iWndWidth - ptV->iGutterW);
            tRect.fH = (float)ptV->iCellH;
            renderer_draw_text(ptV->hRenderer, szExpanded, &tRect,
                               &g_clrText, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
        }

        /* Cursor on this line */
        /* -- [EDIT_TXT]60. STEP: draw the cursor bar on the current line -- */
        if (iLine == ptV->tCursor.iLine)
        {
            int iCurDisp = etxt_display_len(
                ptV->aszLines[iLine], ptV->tCursor.iCol)
                - ptV->iScrollCol;
            float fCx = (float)(ptV->iGutterW
                                 + iCurDisp * ptV->iCellW);
            tRect.fX = fCx;
            tRect.fY = fY;
            tRect.fW = (float)CURSOR_BAR_W;
            tRect.fH = (float)ptV->iCellH;
            renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrCursor);
        }
    }

    renderer_end_draw(ptV->hRenderer);
}

/* ------------------------------------------------------------------
 * Selection helpers
 * ------------------------------------------------------------------ */

/*
 * etxt_sel_order() - order the selection anchor and the cursor into
 *                    a start/end pair (whichever comes first in the
 *                    buffer becomes ptStart).
 *
 * Parameters:
 *   ptV     [IN]  : view whose anchor/cursor are ordered
 *   ptStart [OUT] : earlier of anchor/cursor
 *   ptEnd   [OUT] : later of anchor/cursor
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_render() - to know which lines/columns to highlight
 * - etxt_del_sel() - to know what range to delete
 * - etxt_copy_sel() - to know what range to copy to the clipboard
 *
 */
static void etxt_sel_order(const edit_txt_view_t *ptV,
                            edit_pos_t            *ptStart,
                            edit_pos_t            *ptEnd)
{
    int bBefore;

    /* -- [EDIT_TXT]61. DISPATCH BRANCH: whichever of anchor/cursor comes first becomes start -- */
    bBefore = (ptV->iSelAnchorLine < ptV->tCursor.iLine)
           || (ptV->iSelAnchorLine == ptV->tCursor.iLine
               && ptV->iSelAnchorCol <= ptV->tCursor.iCol);

    if (bBefore)
    {
        ptStart->iLine = ptV->iSelAnchorLine;
        ptStart->iCol  = ptV->iSelAnchorCol;
        ptEnd->iLine   = ptV->tCursor.iLine;
        ptEnd->iCol    = ptV->tCursor.iCol;
    }
    else
    {
        ptStart->iLine = ptV->tCursor.iLine;
        ptStart->iCol  = ptV->tCursor.iCol;
        ptEnd->iLine   = ptV->iSelAnchorLine;
        ptEnd->iCol    = ptV->iSelAnchorCol;
    }
}

/*
 * etxt_has_sel() - report whether a non-empty selection is active
 *                  (an anchor is set and differs from the cursor).
 *
 * Parameters:
 *   ptV [IN] : view whose selection anchor/cursor are compared
 *
 * Returns:
 *   ST_TRUE if a non-empty selection is active, ST_FALSE otherwise
 *
 * This helper is currently called by:
 * - etxt_render() - decides whether to paint the selection highlight
 * - etxt_del_sel() - guards against deleting an empty selection
 * - etxt_copy_sel() - guards against copying an empty selection
 * - etxt_paste() - decides whether to delete a selection before
 *   pasting
 * - etxt_handle_key() - decides whether a key should extend/replace
 *   the selection
 *
 */
static st_bool_t etxt_has_sel(const edit_txt_view_t *ptV)
{
    /* -- [EDIT_TXT]62. GUARD: no anchor set (iSelAnchorLine<0) -> no selection -- */
    if (ptV->iSelAnchorLine < 0) return ST_FALSE;
    /* -- [EDIT_TXT]63. STEP: anchor differs from cursor -> selection is non-empty -- */
    return (st_bool_t)(ptV->iSelAnchorLine != ptV->tCursor.iLine
                    || ptV->iSelAnchorCol  != ptV->tCursor.iCol);
}

/*
 * etxt_sel_clear() - reset the selection anchor to "no selection".
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose selection anchor is cleared
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_del_sel() - clears the selection once it has been deleted
 * - etxt_handle_key() - on any navigation key pressed without SHIFT
 * - etxt_handle_click() - on a click without SHIFT
 *
 */
static void etxt_sel_clear(edit_txt_view_t *ptV)
{
    /* -- [EDIT_TXT]64. STEP: etxt_sel_clear resets the anchor to "no selection" -- */
    ptV->iSelAnchorLine = -1;
    ptV->iSelAnchorCol  =  0;
}

/*
 * etxt_sel_set_anchor() - capture the current cursor position as
 *                         the selection anchor.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose selection anchor is set to the cursor
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on a SHIFT+navigation key when no anchor is
 *   set yet
 * - etxt_handle_click() - on a SHIFT+click when no anchor is set yet
 *
 */
static void etxt_sel_set_anchor(edit_txt_view_t *ptV)
{
    /* -- [EDIT_TXT]65. STEP: etxt_sel_set_anchor captures the cursor as the selection anchor -- */
    ptV->iSelAnchorLine = ptV->tCursor.iLine;
    ptV->iSelAnchorCol  = ptV->tCursor.iCol;
}

/*
 * etxt_del_sel() - delete the active selection: a memmove() on the
 *                  single line for a same-line selection, or a
 *                  merge of the first line's prefix with the last
 *                  line's suffix (freeing every line in between)
 *                  for a multi-line selection. Moves the cursor to
 *                  the selection start and clears the selection.
 *                  A no-op when no selection is active.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose selection is deleted
 *
 * Returns:
 *   ST_NO_ERROR  the selection was deleted (or there was none)
 *   ST_ERROR     malloc() failed building the merged line
 *
 * This helper is currently called by:
 * - etxt_paste() - deletes the selection before pasting over it
 * - etxt_handle_key() - deletes the selection for CTRL+X, CTRL+V,
 *   ENTER, TAB, BACKSPACE, DELETE and the first char of an insert
 *
 */
static st_error_t etxt_del_sel(edit_txt_view_t *ptV)
{
    edit_pos_t  tS;
    edit_pos_t  tE;
    char       *szFirst;
    char       *szLast;
    char       *szMerge;
    int         iPreLen;
    int         iSufLen;
    int         iMergeLen;
    int         iDel;
    int         i;

    /* -- [EDIT_TXT]66. GUARD: no active selection -> no-op -- */
    if (!etxt_has_sel(ptV)) return ST_NO_ERROR;
    etxt_sel_order(ptV, &tS, &tE);

    /* -- [EDIT_TXT]67. DISPATCH BRANCH: same-line selection deleted via memmove -- */
    if (tS.iLine == tE.iLine)
    {
        /* Same-line deletion */
        szFirst = ptV->aszLines[tS.iLine];
        iDel    = tE.iCol - tS.iCol;
        memmove(szFirst + tS.iCol,
                szFirst + tE.iCol,
                strlen(szFirst + tE.iCol) + 1);
    }
    /* -- [EDIT_TXT]68. DISPATCH BRANCH: multi-line del merges first-line prefix + last-line suffix -- */
    else
    {
        /* Multi-line: merge prefix of first line + suffix of last */
        szFirst   = ptV->aszLines[tS.iLine];
        szLast    = ptV->aszLines[tE.iLine];
        iPreLen   = tS.iCol;
        iSufLen   = (int)strlen(szLast) - tE.iCol;
        iMergeLen = iPreLen + iSufLen;
        szMerge   = (char *)malloc((size_t)iMergeLen + 1);
        /* -- [EDIT_TXT]69. GUARD: malloc failure building the merged line -> return ST_ERROR -- */
        if (szMerge == NULL) { LOG_ERROR("malloc failed"); return ST_ERROR; }

        memcpy(szMerge, szFirst, (size_t)iPreLen);
        memcpy(szMerge + iPreLen,
               szLast + tE.iCol, (size_t)iSufLen + 1);

        free(ptV->aszLines[tS.iLine]);
        ptV->aszLines[tS.iLine] = szMerge;

        /* Free intermediate + last line, close the gap */
        /* -- [EDIT_TXT]70. STEP: free the intermediate/last lines and close the array gap -- */
        for (i = tS.iLine + 1; i <= tE.iLine; i++)
            free(ptV->aszLines[i]);

        iDel = tE.iLine - tS.iLine;
        memmove(ptV->aszLines + tS.iLine + 1,
                ptV->aszLines + tE.iLine + 1,
                (size_t)(ptV->iLineCount - tE.iLine - 1)
                * sizeof(char *));
        ptV->iLineCount -= iDel;
    }

    /* -- [EDIT_TXT]71. RESULT: cursor moves to selection start, selection cleared, bDirty set -- */
    ptV->tCursor = tS;
    etxt_sel_clear(ptV);
    ptV->bDirty = ST_TRUE;
    (void)iDel;
    return ST_NO_ERROR;
}

/*
 * etxt_copy_sel() - build the selected text (same-line direct copy,
 *                   or first-line-suffix + middle-lines +
 *                   last-line-prefix joined by '\n' for a
 *                   multi-line selection) and push it to the OS
 *                   clipboard. A no-op when no selection is active.
 *
 * Parameters:
 *   ptV [IN] : view whose selection is copied
 *
 * Returns:
 *   ST_NO_ERROR  always (clipboard failure is not propagated)
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on CTRL+C and CTRL+X
 *
 */
static st_error_t etxt_copy_sel(edit_txt_view_t *ptV)
{
    char       szBuf[EDIT_TXT_CLIP_MAX];
    edit_pos_t tS;
    edit_pos_t tE;
    int        iPos = 0;
    int        iLine;
    int        iLen;

    /* -- [EDIT_TXT]72. GUARD: no active selection -> no-op -- */
    if (!etxt_has_sel(ptV)) return ST_NO_ERROR;
    etxt_sel_order(ptV, &tS, &tE);

    /* -- [EDIT_TXT]73. DISPATCH BRANCH: same-line selection copied directly -- */
    if (tS.iLine == tE.iLine)
    {
        iLen = tE.iCol - tS.iCol;
        if (iLen > 0 && iPos + iLen < EDIT_TXT_CLIP_MAX)
        {
            memcpy(szBuf, ptV->aszLines[tS.iLine] + tS.iCol,
                   (size_t)iLen);
            iPos += iLen;
        }
    }
    /* -- [EDIT_TXT]74. DISPATCH BRANCH: multi-line copy joins first + middle + last-line parts -- */
    else
    {
        /* First line: from tS.iCol to end */
        iLen = (int)strlen(ptV->aszLines[tS.iLine]) - tS.iCol;
        if (iLen > 0 && iPos + iLen < EDIT_TXT_CLIP_MAX)
        {
            memcpy(szBuf + iPos,
                   ptV->aszLines[tS.iLine] + tS.iCol,
                   (size_t)iLen);
            iPos += iLen;
        }
        if (iPos < EDIT_TXT_CLIP_MAX) szBuf[iPos++] = '\n';

        /* Middle lines */
        for (iLine = tS.iLine + 1; iLine < tE.iLine; iLine++)
        {
            iLen = (int)strlen(ptV->aszLines[iLine]);
            if (iPos + iLen + 1 >= EDIT_TXT_CLIP_MAX) break;
            memcpy(szBuf + iPos, ptV->aszLines[iLine],
                   (size_t)iLen);
            iPos += iLen;
            szBuf[iPos++] = '\n';
        }

        /* Last line: from 0 to tE.iCol */
        if (tE.iCol > 0 && iPos + tE.iCol < EDIT_TXT_CLIP_MAX)
        {
            memcpy(szBuf + iPos, ptV->aszLines[tE.iLine],
                   (size_t)tE.iCol);
            iPos += tE.iCol;
        }
    }

    szBuf[iPos] = '\0';
    /* -- [EDIT_TXT]75. RESULT: non-empty buffer is pushed to the OS clipboard -- */
    if (iPos > 0)
        gui_clipboard_set_text(szBuf);
    return ST_NO_ERROR;
}

/*
 * etxt_paste() - read the OS clipboard and insert it at the cursor,
 *               deleting any active selection first; '\r' bytes are
 *               skipped, '\n' inserts a new line, any other byte is
 *               inserted as a character.
 *
 * Parameters:
 *   ptV [IN/OUT] : view the clipboard text is inserted into
 *
 * Returns:
 *   ST_NO_ERROR  pasted (or the clipboard was empty/unreadable)
 *   ST_ERROR     etxt_del_sel()/etxt_insert_newline()/
 *                etxt_insert_char() failed
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on CTRL+V
 *
 */
static st_error_t etxt_paste(edit_txt_view_t *ptV)
{
    char  szClip[EDIT_TXT_CLIP_MAX];
    char *p;

    /* -- [EDIT_TXT]76. GUARD: clipboard read failure -> silently do nothing -- */
    if (gui_clipboard_get_text(szClip, sizeof(szClip)) != ST_NO_ERROR)
        return ST_NO_ERROR;

    /* -- [EDIT_TXT]77. STEP: delete any active selection before pasting -- */
    if (etxt_has_sel(ptV))
    {
        if (etxt_del_sel(ptV) != ST_NO_ERROR) return ST_ERROR;
    }

    /* -- [EDIT_TXT]78. DISPATCH BRANCH: CR skipped, LF inserts newline, any other char inserted -- */
    for (p = szClip; *p != '\0'; p++)
    {
        if (*p == '\r') continue;
        if (*p == '\n')
        {
            if (etxt_insert_newline(ptV) != ST_NO_ERROR)
                return ST_ERROR;
        }
        else
        {
            if (etxt_insert_char(ptV, *p) != ST_NO_ERROR)
                return ST_ERROR;
        }
    }
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Edit operations
 * ------------------------------------------------------------------ */

/*
 * etxt_insert_char() - insert one character at the cursor, growing
 *                      the current line by one byte and advancing
 *                      the cursor; silently ignored once the line
 *                      reaches EDIT_TXT_MAX_LINE_LEN-1.
 *
 * Parameters:
 *   ptV [IN/OUT] : view the character is inserted into
 *   c   [IN]     : character to insert
 *
 * Returns:
 *   ST_NO_ERROR  inserted (or silently ignored: line full)
 *   ST_ERROR     realloc() failed
 *
 * This helper is currently called by:
 * - etxt_paste() - inserts each non-newline byte of pasted text
 * - etxt_handle_key() - inserts a literal TAB, and inserts the
 *   character on any other printable key
 *
 */
static st_error_t etxt_insert_char(edit_txt_view_t *ptV, char c)
{
    char  *szLine;
    char  *szNew;
    int    iLen;

    szLine = ptV->aszLines[ptV->tCursor.iLine];
    iLen   = (int)strlen(szLine);
    /* -- [EDIT_TXT]79. GUARD: line already at EDIT_TXT_MAX_LINE_LEN-1 -> silently ignore -- */
    if (iLen >= EDIT_TXT_MAX_LINE_LEN - 1)
        return ST_NO_ERROR;  /* line full: silently ignore */

    szNew = (char *)realloc(szLine, (size_t)iLen + 2);
    /* -- [EDIT_TXT]80. GUARD: realloc failure -> return ST_ERROR -- */
    if (szNew == NULL)
    {
        LOG_ERROR("realloc failed inserting char");
        return ST_ERROR;
    }
    ptV->aszLines[ptV->tCursor.iLine] = szNew;

    /* -- [EDIT_TXT]81. STEP: shift tail right, insert char, advance cursor, mark dirty -- */
    memmove(szNew + ptV->tCursor.iCol + 1,
            szNew + ptV->tCursor.iCol,
            (size_t)(iLen - ptV->tCursor.iCol) + 1);
    szNew[ptV->tCursor.iCol] = c;
    ptV->tCursor.iCol++;
    ptV->bDirty = ST_TRUE;
    return ST_NO_ERROR;
}

/*
 * etxt_insert_newline() - split the current line at the cursor:
 *                         the current line is truncated to what is
 *                         before the cursor, and a new line holding
 *                         what was after the cursor is inserted
 *                         right after it; the cursor moves to
 *                         column 0 of that new line.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose current line is split
 *
 * Returns:
 *   ST_NO_ERROR  the line was split
 *   ST_ERROR     etxt_alloc_line_slot() or malloc() failed
 *
 * This helper is currently called by:
 * - etxt_paste() - inserts a line break for each '\n' in the
 *   pasted text
 * - etxt_handle_key() - on ENTER
 *
 */
static st_error_t etxt_insert_newline(edit_txt_view_t *ptV)
{
    char *szLine;
    char *szNewLine;
    int   iSufLen;
    int   iLine;

    /* -- [EDIT_TXT]82. GUARD: etxt_alloc_line_slot failure -> return ST_ERROR -- */
    if (etxt_alloc_line_slot(ptV) != ST_NO_ERROR) return ST_ERROR;

    szLine   = ptV->aszLines[ptV->tCursor.iLine];
    iSufLen  = (int)strlen(szLine) - ptV->tCursor.iCol;
    szNewLine = (char *)malloc((size_t)iSufLen + 1);
    /* -- [EDIT_TXT]83. GUARD: malloc failure for the suffix line -> return ST_ERROR -- */
    if (szNewLine == NULL) { LOG_ERROR("malloc failed"); return ST_ERROR; }
    memcpy(szNewLine, szLine + ptV->tCursor.iCol, (size_t)iSufLen + 1);
    /* -- [EDIT_TXT]84. STEP: truncate the current line at the cursor and shrink its allocation -- */
    szLine[ptV->tCursor.iCol] = '\0';  /* truncate current line */

    /* Realloc current line (shrink) — ignore failure, just wastes mem */
    {
        char *szShrunk = (char *)realloc(szLine,
                                          (size_t)ptV->tCursor.iCol + 1);
        if (szShrunk != NULL)
            ptV->aszLines[ptV->tCursor.iLine] = szShrunk;
    }

    /* Insert new line after current */
    /* -- [EDIT_TXT]85. STEP: insert the new line after the current one and move the cursor to it -- */
    iLine = ptV->tCursor.iLine + 1;
    memmove(ptV->aszLines + iLine + 1,
            ptV->aszLines + iLine,
            (size_t)(ptV->iLineCount - iLine) * sizeof(char *));
    ptV->aszLines[iLine] = szNewLine;
    ptV->iLineCount++;

    ptV->tCursor.iLine = iLine;
    ptV->tCursor.iCol  = 0;
    ptV->bDirty = ST_TRUE;
    return ST_NO_ERROR;
}

/*
 * etxt_del_back() - delete the character before the cursor
 *                   (backspace): shifts the current line left when
 *                   the cursor is mid-line, or merges the current
 *                   line into the previous one when at column 0 of
 *                   a non-first line. A no-op at the very start of
 *                   the buffer.
 *
 * Parameters:
 *   ptV [IN/OUT] : view the character/line-merge is applied to
 *
 * Returns:
 *   ST_NO_ERROR  deleted/merged (or a no-op at buffer start)
 *   ST_ERROR     malloc() failed building the merged line
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on BACKSPACE, when no selection is active
 *
 */
static st_error_t etxt_del_back(edit_txt_view_t *ptV)
{
    char *szLine;
    char *szPrev;
    char *szMerge;
    int   iPrevLen;
    int   iLen;

    /* -- [EDIT_TXT]86. DISPATCH BRANCH: cursor mid-line -> delete the char before it -- */
    if (ptV->tCursor.iCol > 0)
    {
        szLine = ptV->aszLines[ptV->tCursor.iLine];
        memmove(szLine + ptV->tCursor.iCol - 1,
                szLine + ptV->tCursor.iCol,
                strlen(szLine + ptV->tCursor.iCol) + 1);
        ptV->tCursor.iCol--;
        ptV->bDirty = ST_TRUE;
    }
    /* -- [EDIT_TXT]87. DISPATCH BRANCH: col 0 on a non-first line -> merge with previous line -- */
    else if (ptV->tCursor.iLine > 0)
    {
        /* Merge with previous line */
        szPrev    = ptV->aszLines[ptV->tCursor.iLine - 1];
        szLine    = ptV->aszLines[ptV->tCursor.iLine];
        iPrevLen  = (int)strlen(szPrev);
        iLen      = (int)strlen(szLine);
        szMerge   = (char *)malloc((size_t)(iPrevLen + iLen) + 1);
        /* -- [EDIT_TXT]88. GUARD: malloc failure building the merged line -> return ST_ERROR -- */
        if (szMerge == NULL) { LOG_ERROR("malloc failed"); return ST_ERROR; }
        memcpy(szMerge, szPrev, (size_t)iPrevLen);
        memcpy(szMerge + iPrevLen, szLine, (size_t)iLen + 1);

        free(ptV->aszLines[ptV->tCursor.iLine - 1]);
        free(ptV->aszLines[ptV->tCursor.iLine]);
        ptV->aszLines[ptV->tCursor.iLine - 1] = szMerge;
        memmove(ptV->aszLines + ptV->tCursor.iLine,
                ptV->aszLines + ptV->tCursor.iLine + 1,
                (size_t)(ptV->iLineCount - ptV->tCursor.iLine - 1)
                * sizeof(char *));
        ptV->iLineCount--;
        ptV->tCursor.iLine--;
        ptV->tCursor.iCol = iPrevLen;
        ptV->bDirty = ST_TRUE;
    }
    return ST_NO_ERROR;
}

/*
 * etxt_del_fwd() - delete the character at the cursor (forward
 *                  delete): shifts the current line left when the
 *                  cursor is before end-of-line, or merges the next
 *                  line into the current one when at end-of-line of
 *                  a non-last line. A no-op at the very end of the
 *                  buffer.
 *
 * Parameters:
 *   ptV [IN/OUT] : view the character/line-merge is applied to
 *
 * Returns:
 *   ST_NO_ERROR  deleted/merged (or a no-op at buffer end)
 *   ST_ERROR     malloc() failed building the merged line
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on DELETE, when no selection is active
 *
 */
static st_error_t etxt_del_fwd(edit_txt_view_t *ptV)
{
    char *szLine;
    char *szNext;
    char *szMerge;
    int   iLen;
    int   iNextLen;

    szLine = ptV->aszLines[ptV->tCursor.iLine];
    iLen   = (int)strlen(szLine);

    /* -- [EDIT_TXT]89. DISPATCH BRANCH: cursor before end-of-line -> delete the char at it -- */
    if (ptV->tCursor.iCol < iLen)
    {
        memmove(szLine + ptV->tCursor.iCol,
                szLine + ptV->tCursor.iCol + 1,
                (size_t)(iLen - ptV->tCursor.iCol));
        ptV->bDirty = ST_TRUE;
    }
    /* -- [EDIT_TXT]90. DISPATCH BRANCH: end-of-line on a non-last line -> merge with next line -- */
    else if (ptV->tCursor.iLine < ptV->iLineCount - 1)
    {
        szNext   = ptV->aszLines[ptV->tCursor.iLine + 1];
        iNextLen = (int)strlen(szNext);
        szMerge  = (char *)malloc((size_t)(iLen + iNextLen) + 1);
        /* -- [EDIT_TXT]91. GUARD: malloc failure building the merged line -> return ST_ERROR -- */
        if (szMerge == NULL) { LOG_ERROR("malloc failed"); return ST_ERROR; }
        memcpy(szMerge, szLine, (size_t)iLen);
        memcpy(szMerge + iLen, szNext, (size_t)iNextLen + 1);

        free(ptV->aszLines[ptV->tCursor.iLine]);
        free(ptV->aszLines[ptV->tCursor.iLine + 1]);
        ptV->aszLines[ptV->tCursor.iLine] = szMerge;
        memmove(ptV->aszLines + ptV->tCursor.iLine + 1,
                ptV->aszLines + ptV->tCursor.iLine + 2,
                (size_t)(ptV->iLineCount - ptV->tCursor.iLine - 2)
                * sizeof(char *));
        ptV->iLineCount--;
        ptV->bDirty = ST_TRUE;
    }
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Word navigation helpers
 * ------------------------------------------------------------------ */

/*
 * etxt_is_word_char() - report whether c is a "word" character
 *                       (alphanumeric or '_') for word-navigation
 *                       purposes.
 *
 * Parameters:
 *   c [IN] : character to classify
 *
 * Returns:
 *   non-zero if c is alphanumeric or '_', zero otherwise
 *
 * This helper is currently called by:
 * - etxt_move_word_left() - finds the start of the previous word
 * - etxt_move_word_right() - finds the end of the next word
 *
 */
static int etxt_is_word_char(char c)
{
    return (isalnum((unsigned char)c) || c == '_');
}

/*
 * etxt_move_word_left() - move the cursor to the start of the
 *                         previous word, skipping any separators
 *                         first; wraps to the end of the previous
 *                         line when already at column 0.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose cursor is moved
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on CTRL+LEFT
 *
 */
static void etxt_move_word_left(edit_txt_view_t *ptV)
{
    const char *szLine = ptV->aszLines[ptV->tCursor.iLine];
    int         iCol   = ptV->tCursor.iCol;

    /* -- [EDIT_TXT]92. DISPATCH BRANCH: column 0 -> wrap to end of previous line (if any) -- */
    if (iCol == 0)
    {
        if (ptV->tCursor.iLine > 0)
        {
            ptV->tCursor.iLine--;
            ptV->tCursor.iCol =
                (int)strlen(ptV->aszLines[ptV->tCursor.iLine]);
        }
        return;
    }
    /* -- [EDIT_TXT]93. STEP: skip separators then the word itself moving left -- */
    iCol--;
    while (iCol > 0 && !etxt_is_word_char(szLine[iCol - 1]))
        iCol--;
    while (iCol > 0 && etxt_is_word_char(szLine[iCol - 1]))
        iCol--;
    ptV->tCursor.iCol = iCol;
}

/*
 * etxt_move_word_right() - move the cursor to the end of the next
 *                          word, skipping any separators first;
 *                          wraps to the start of the next line when
 *                          already at end-of-line.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose cursor is moved
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - on CTRL+RIGHT
 *
 */
static void etxt_move_word_right(edit_txt_view_t *ptV)
{
    const char *szLine = ptV->aszLines[ptV->tCursor.iLine];
    int         iLen   = (int)strlen(szLine);
    int         iCol   = ptV->tCursor.iCol;

    /* -- [EDIT_TXT]94. DISPATCH BRANCH: col at/past EOL -> wrap to start of next line (if any) -- */
    if (iCol >= iLen)
    {
        if (ptV->tCursor.iLine < ptV->iLineCount - 1)
        {
            ptV->tCursor.iLine++;
            ptV->tCursor.iCol = 0;
        }
        return;
    }
    /* -- [EDIT_TXT]95. STEP: skip separators then the word itself moving right -- */
    while (iCol < iLen && !etxt_is_word_char(szLine[iCol])) iCol++;
    while (iCol < iLen &&  etxt_is_word_char(szLine[iCol])) iCol++;
    ptV->tCursor.iCol = iCol;
}

/*
 * etxt_clamp_col() - clamp the cursor's column to the length of its
 *                    (possibly shorter) current line.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose cursor column is clamped
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_handle_key() - after UP, DOWN, PAGE_UP and PAGE_DOWN
 *
 */
static void etxt_clamp_col(edit_txt_view_t *ptV)
{
    int iLen = (int)strlen(ptV->aszLines[ptV->tCursor.iLine]);
    /* -- [EDIT_TXT]96. GUARD: cursor column beyond the (shorter) line -> clamp to line length -- */
    if (ptV->tCursor.iCol > iLen)
        ptV->tCursor.iCol = iLen;
}

/* ------------------------------------------------------------------
 * Key handler
 * ------------------------------------------------------------------ */

/*
 * etxt_handle_key() - dispatch one GUI_EVT_KEY_DOWN event: CTRL+
 *                     letter shortcuts (select-all, copy, cut,
 *                     paste, save, undo), navigation (with optional
 *                     SHIFT to extend the selection), editing keys
 *                     (ENTER/TAB/BACKSPACE/DELETE/ESCAPE) and
 *                     printable-character insertion; rescrolls,
 *                     refreshes the title and repaints on any
 *                     handled key.
 *
 * Parameters:
 *   ptV    [IN/OUT] : view the key is applied to
 *   eKey   [IN]     : logical key code (GUI_KEY_*)
 *   cChar  [IN]     : character payload for GUI_KEY_PRINTABLE keys
 *   uiMods [IN]     : modifier bitmask (GUI_MOD_SHIFT/GUI_MOD_CTRL)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_event_callback() - on GUI_EVT_KEY_DOWN
 *
 */
static void etxt_handle_key(edit_txt_view_t *ptV,
                             gui_key_t        eKey,
                             char             cChar,
                             st_u8_t          uiMods)
{
    int       iVisRows;
    int       bShift;
    int       bCtrl;
    int       iLen;

    bShift = (uiMods & GUI_MOD_SHIFT) != 0;
    bCtrl  = (uiMods & GUI_MOD_CTRL)  != 0;

    iVisRows = (ptV->iCellH > 0) ? ptV->iWndHeight / ptV->iCellH : 10;
    if (iVisRows < 1) iVisRows = 1;

    /* CTRL+letter shortcuts (forwarded as GUI_KEY_PRINTABLE+'A'..'Z') */
    if (bCtrl && eKey >= GUI_KEY_PRINTABLE)
    {
        int iLetter = (int)(eKey - GUI_KEY_PRINTABLE);
        switch (iLetter)
        {
        case 'A':
            /* -- [EDIT_TXT]97. DISPATCH BRANCH: CTRL+A selects the entire buffer -- */
            /* Select all — navigation, no buffer change */
            ptV->bUndoGroupInsert = ST_FALSE;
            ptV->iSelAnchorLine   = 0;
            ptV->iSelAnchorCol    = 0;
            ptV->tCursor.iLine    = ptV->iLineCount - 1;
            ptV->tCursor.iCol     =
                (int)strlen(ptV->aszLines[ptV->iLineCount - 1]);
            break;
        /* -- [EDIT_TXT]98. DISPATCH BRANCH: CTRL+C copies the selection -- */
        case 'C':
            ptV->bUndoGroupInsert = ST_FALSE;
            etxt_copy_sel(ptV);
            return;
        /* -- [EDIT_TXT]99. DISPATCH BRANCH: CTRL+X cuts selection (copy+delete, own undo snapshot) -- */
        case 'X':
            ptV->bUndoGroupInsert = ST_FALSE;
            etxt_copy_sel(ptV);
            if (etxt_has_sel(ptV))
            {
                etxt_undo_push(ptV);
                etxt_del_sel(ptV);
                etxt_recalc_gutter(ptV);
            }
            break;
        /* -- [EDIT_TXT]100. DISPATCH BRANCH: CTRL+V pastes the clipboard (with its own undo snapshot) -- */
        case 'V':
            ptV->bUndoGroupInsert = ST_FALSE;
            etxt_undo_push(ptV);
            if (etxt_has_sel(ptV)) etxt_del_sel(ptV);
            etxt_paste(ptV);
            etxt_recalc_gutter(ptV);
            break;
        /* -- [EDIT_TXT]101. DISPATCH BRANCH: CTRL+S saves only when bDirty -- */
        case 'S':
            ptV->bUndoGroupInsert = ST_FALSE;
            if (ptV->bDirty)
            {
                if (etxt_save(ptV) == ST_NO_ERROR)
                    etxt_update_title(ptV);
                else
                    LOG_ERROR("save failed for '%s'", ptV->szPath);
            }
            return;
        /* -- [EDIT_TXT]102. DISPATCH BRANCH: CTRL+Z pops the undo ring -- */
        case 'Z':
            etxt_undo_pop(ptV);
            etxt_recalc_gutter(ptV);
            break;
        /* -- [EDIT_TXT]103. DISPATCH BRANCH: unrecognized CTRL+letter is ignored (default, no redraw) -- */
        default:
            return;
        }
        etxt_scroll_to_cursor(ptV);
        gui_invalidate(ptV->hWnd);
        return;
    }

    /* Navigation with optional SHIFT to extend selection */
    switch (eKey)
    {
    case GUI_KEY_LEFT:
        /* -- [EDIT_TXT]104. DISPATCH BRANCH: LEFT moves cursor (word-left w/ CTRL, else char/wrap) -- */
        /* -- [EDIT_TXT]105. STEP: SHIFT extends selection; else cleared first - same for every nav case -- */
        ptV->bUndoGroupInsert = ST_FALSE;
        if (!bShift) etxt_sel_clear(ptV);
        else if (!etxt_has_sel(ptV) && !bShift)
            ; /* nothing */
        else if (bShift && ptV->iSelAnchorLine < 0)
            etxt_sel_set_anchor(ptV);

        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);

        if (bCtrl)
            etxt_move_word_left(ptV);
        else if (ptV->tCursor.iCol > 0)
            ptV->tCursor.iCol--;
        else if (ptV->tCursor.iLine > 0)
        {
            ptV->tCursor.iLine--;
            ptV->tCursor.iCol =
                (int)strlen(ptV->aszLines[ptV->tCursor.iLine]);
        }
        break;

    /* -- [EDIT_TXT]106. DISPATCH BRANCH: RIGHT moves cursor (word-right w/ CTRL, else char/wrap) -- */
    case GUI_KEY_RIGHT:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);

        if (bCtrl)
            etxt_move_word_right(ptV);
        else
        {
            iLen = (int)strlen(ptV->aszLines[ptV->tCursor.iLine]);
            if (ptV->tCursor.iCol < iLen)
                ptV->tCursor.iCol++;
            else if (ptV->tCursor.iLine < ptV->iLineCount - 1)
            {
                ptV->tCursor.iLine++;
                ptV->tCursor.iCol = 0;
            }
        }
        break;

    /* -- [EDIT_TXT]107. DISPATCH BRANCH: UP moves to the previous line, clamping the column -- */
    case GUI_KEY_UP:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);
        if (ptV->tCursor.iLine > 0)
        {
            ptV->tCursor.iLine--;
            etxt_clamp_col(ptV);
        }
        break;

    /* -- [EDIT_TXT]108. DISPATCH BRANCH: DOWN moves to the next line, clamping the column -- */
    case GUI_KEY_DOWN:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);
        if (ptV->tCursor.iLine < ptV->iLineCount - 1)
        {
            ptV->tCursor.iLine++;
            etxt_clamp_col(ptV);
        }
        break;

    /* -- [EDIT_TXT]109. DISPATCH BRANCH: HOME moves to column 0 (CTRL: also to line 0) -- */
    case GUI_KEY_HOME:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);
        if (bCtrl)
        {
            ptV->tCursor.iLine = 0;
            ptV->tCursor.iCol  = 0;
        }
        else
            ptV->tCursor.iCol = 0;
        break;

    /* -- [EDIT_TXT]110. DISPATCH BRANCH: END moves to end-of-line (CTRL: also to the last line) -- */
    case GUI_KEY_END:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);
        if (bCtrl)
        {
            ptV->tCursor.iLine = ptV->iLineCount - 1;
            ptV->tCursor.iCol  =
                (int)strlen(ptV->aszLines[ptV->tCursor.iLine]);
        }
        else
            ptV->tCursor.iCol =
                (int)strlen(ptV->aszLines[ptV->tCursor.iLine]);
        break;

    /* -- [EDIT_TXT]111. DISPATCH BRANCH: PAGE_UP moves the cursor up by one screen of rows -- */
    case GUI_KEY_PAGE_UP:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);
        ptV->tCursor.iLine -= iVisRows;
        if (ptV->tCursor.iLine < 0) ptV->tCursor.iLine = 0;
        etxt_clamp_col(ptV);
        break;

    /* -- [EDIT_TXT]112. DISPATCH BRANCH: PAGE_DOWN moves the cursor down by one screen of rows -- */
    case GUI_KEY_PAGE_DOWN:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (bShift && ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
        if (!bShift) etxt_sel_clear(ptV);
        ptV->tCursor.iLine += iVisRows;
        if (ptV->tCursor.iLine >= ptV->iLineCount)
            ptV->tCursor.iLine = ptV->iLineCount - 1;
        etxt_clamp_col(ptV);
        break;

    /* -- [EDIT_TXT]113. DISPATCH BRANCH: ENTER inserts a newline (with its own undo snapshot) -- */
    case GUI_KEY_ENTER:
        ptV->bUndoGroupInsert = ST_FALSE;
        etxt_undo_push(ptV);
        if (etxt_has_sel(ptV)) etxt_del_sel(ptV);
        etxt_insert_newline(ptV);
        etxt_recalc_gutter(ptV);
        break;

    /* -- [EDIT_TXT]114. DISPATCH BRANCH: TAB inserts a literal tab, breaking any insert-undo group -- */
    case GUI_KEY_TAB:
        /* Tab treated as an insert group-breaker (structural indent) */
        ptV->bUndoGroupInsert = ST_FALSE;
        etxt_undo_push(ptV);
        if (etxt_has_sel(ptV)) etxt_del_sel(ptV);
        etxt_insert_char(ptV, '\t');
        ptV->bUndoGroupInsert = ST_FALSE;
        break;

    /* -- [EDIT_TXT]115. DISPATCH BRANCH: BACKSPACE deletes selection or the char before cursor -- */
    case GUI_KEY_BACKSPACE:
        ptV->bUndoGroupInsert = ST_FALSE;
        etxt_undo_push(ptV);
        if (etxt_has_sel(ptV))
        {
            etxt_del_sel(ptV);
            etxt_recalc_gutter(ptV);
        }
        else
        {
            etxt_del_back(ptV);
            etxt_recalc_gutter(ptV);
        }
        break;

    /* -- [EDIT_TXT]116. DISPATCH BRANCH: DELETE deletes the selection or the char at the cursor -- */
    case GUI_KEY_DELETE:
        ptV->bUndoGroupInsert = ST_FALSE;
        etxt_undo_push(ptV);
        if (etxt_has_sel(ptV))
        {
            etxt_del_sel(ptV);
            etxt_recalc_gutter(ptV);
        }
        else
        {
            etxt_del_fwd(ptV);
            etxt_recalc_gutter(ptV);
        }
        break;

    /* -- [EDIT_TXT]117. DISPATCH BRANCH: ESCAPE requests non-blocking close, logging if dirty -- */
    case GUI_KEY_ESCAPE:
        ptV->bUndoGroupInsert = ST_FALSE;
        if (ptV->bDirty)
            LOG_INFO("edit: closed '%s' with unsaved changes",
                     ptV->szPath);
        gui_request_close(ptV->hWnd);
        return;

    /* -- [EDIT_TXT]118. DISPATCH BRANCH: default: printable key inserts a char; else ignored -- */
    default:
        if (eKey >= GUI_KEY_PRINTABLE && !bCtrl)
        {
            /* Group consecutive inserts: push only on first of a run */
            if (!ptV->bUndoGroupInsert)
                etxt_undo_push(ptV);
            ptV->bUndoGroupInsert = ST_TRUE;
            if (etxt_has_sel(ptV))
            {
                etxt_del_sel(ptV);
                ptV->bUndoGroupInsert = ST_FALSE; /* sel+insert = one */
            }
            etxt_insert_char(ptV, cChar);
            etxt_recalc_gutter(ptV);
        }
        else
        {
            return;  /* unhandled key: no redraw */
        }
        break;
    }

    /* -- [EDIT_TXT]119. RESULT: after a handled key, rescroll to cursor, refresh title, repaint -- */
    etxt_scroll_to_cursor(ptV);
    etxt_update_title(ptV);
    gui_invalidate(ptV->hWnd);
}

/* ------------------------------------------------------------------
 * Mouse click: set cursor
 * ------------------------------------------------------------------ */

/*
 * etxt_handle_click() - map a clicked pixel position to a line and
 *                       byte column and move the cursor there;
 *                       SHIFT extends the selection from the
 *                       existing (or newly set) anchor, otherwise
 *                       the selection is cleared.
 *
 * Parameters:
 *   ptV    [IN/OUT] : view the click is applied to
 *   iX     [IN]     : clicked pixel X, window-relative
 *   iY     [IN]     : clicked pixel Y, window-relative
 *   uiMods [IN]     : modifier bitmask (GUI_MOD_SHIFT)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - etxt_event_callback() - on GUI_EVT_MOUSE_DOWN, left button
 *
 */
static void etxt_handle_click(edit_txt_view_t *ptV, int iX, int iY,
                               st_u8_t uiMods)
{
    int iLine;
    int iDispCol;
    int iByteCol;

    /* -- [EDIT_TXT]120. STEP: map pixel (iX,iY) to line + byte column, clamped to valid bounds -- */
    iLine = ptV->iScrollLine + iY / ptV->iCellH;
    if (iLine >= ptV->iLineCount)
        iLine = ptV->iLineCount - 1;
    if (iLine < 0) iLine = 0;

    iDispCol = ptV->iScrollCol + (iX - ptV->iGutterW) / ptV->iCellW;
    if (iDispCol < 0) iDispCol = 0;

    iByteCol = etxt_byte_col_from_disp(ptV->aszLines[iLine], iDispCol);

    /* -- [EDIT_TXT]121. DISPATCH BRANCH: SHIFT extends selection from anchor; else cleared -- */
    if (uiMods & GUI_MOD_SHIFT)
    {
        if (ptV->iSelAnchorLine < 0) etxt_sel_set_anchor(ptV);
    }
    else
        etxt_sel_clear(ptV);

    ptV->tCursor.iLine = iLine;
    ptV->tCursor.iCol  = iByteCol;
    gui_invalidate(ptV->hWnd);
}

/* ------------------------------------------------------------------
 * GUI event callback
 * ------------------------------------------------------------------ */

/*
 * etxt_event_callback() - GUI event dispatcher for this view:
 *                         creates the renderer and font metrics on
 *                         the first GUI_EVT_PAINT then repaints on
 *                         every one, tracks resize, forwards
 *                         keyboard/mouse/scroll events to their
 *                         handlers, and finalizes the backup and
 *                         releases the renderer on GUI_EVT_CLOSE.
 *
 * Parameters:
 *   hWnd    [IN] : window the event belongs to
 *   ptEvent [IN] : event descriptor (type + payload)
 *   pCtx    [IN] : edit_txt_view_t* passed back as pUserCtx
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - not called directly by name: registered as the pfnEvent
 *   callback of the GUI window in edit_txt_open(), invoked by the
 *   GUI dispatch thread for every event on this window
 *
 */
static void etxt_event_callback(gui_window_t  hWnd,
                                 gui_event_t  *ptEvent,
                                 void         *pCtx)
{
    edit_txt_view_t *ptV = (edit_txt_view_t *)pCtx;
    int              iVisRows;

    /* -- [EDIT_TXT]122. GUARD: NULL ptV or ptEvent -> ignore the event -- */
    if (ptV == NULL || ptEvent == NULL) return;

    switch (ptEvent->eType)
    {
    case GUI_EVT_PAINT:
        /* -- [EDIT_TXT]123. DISPATCH BRANCH: GUI_EVT_PAINT: create renderer once, then render -- */
        if (ptV->hRenderer == NULL)
        {
            renderer_create(hWnd, &ptV->hRenderer);
            if (ptV->hRenderer != NULL)
            {
                renderer_get_font_metrics(ptV->hRenderer,
                                          RENDERER_FONT_MONO,
                                          &ptV->iCellW, &ptV->iCellH);
                etxt_recalc_gutter(ptV);
            }
        }
        if (ptV->hRenderer != NULL)
        {
            etxt_update_title(ptV);
            etxt_render(ptV);
        }
        break;

    /* -- [EDIT_TXT]124. DISPATCH BRANCH: GUI_EVT_RESIZE updates the tracked window size -- */
    case GUI_EVT_RESIZE:
        gui_handle_resize_event(hWnd, ptEvent,
                                 &ptV->iWndWidth, &ptV->iWndHeight,
                                 ptV->hRenderer);
        break;

    /* -- [EDIT_TXT]125. DISPATCH BRANCH: GUI_EVT_KEY_DOWN dispatches to etxt_handle_key -- */
    case GUI_EVT_KEY_DOWN:
        etxt_handle_key(ptV,
                         ptEvent->uData.tKey.eKey,
                         ptEvent->uData.tKey.cChar,
                         ptEvent->uData.tKey.uiMods);
        break;

    /* -- [EDIT_TXT]126. DISPATCH BRANCH: GUI_EVT_MOUSE_DOWN dispatches left click to handle_click -- */
    case GUI_EVT_MOUSE_DOWN:
        if (ptEvent->uData.tMouse.eBtn == GUI_MOUSE_LEFT
        &&  ptV->iCellH > 0 && ptV->iCellW > 0)
        {
            etxt_handle_click(ptV,
                               ptEvent->uData.tMouse.iX,
                               ptEvent->uData.tMouse.iY,
                               0);
        }
        break;

    /* -- [EDIT_TXT]127. DISPATCH BRANCH: GUI_EVT_SCROLL clamps iScrollLine to [0, iLineCount-1] -- */
    case GUI_EVT_SCROLL:
        iVisRows = (ptV->iCellH > 0)
                   ? ptV->iWndHeight / ptV->iCellH : 1;
        ptV->iScrollLine -= ptEvent->uData.tScroll.iDelta;
        if (ptV->iScrollLine < 0)
            ptV->iScrollLine = 0;
        if (ptV->iScrollLine > ptV->iLineCount - 1)
            ptV->iScrollLine = ptV->iLineCount - 1;
        (void)iVisRows;
        gui_invalidate(hWnd);
        break;

    /* -- [EDIT_TXT]128. DISPATCH BRANCH: GUI_EVT_CLOSE finalizes backup, releases the renderer -- */
    case GUI_EVT_CLOSE:
        etxt_finalize_backup(ptV);
        if (ptV->hRenderer != NULL)
        {
            renderer_destroy(&ptV->hRenderer);
            ptV->hRenderer = NULL;
        }
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------ */

st_error_t edit_txt_open(const char       *szPath,
                          edit_txt_view_t **pptView)
{
    edit_txt_view_t *ptV = NULL;
    gui_wnd_desc_t   tDesc;
    st_error_t       eRet = ST_ERROR;

    LOG_TRACE("szPath=%s pptView=%p",
              szPath ? szPath : "(null)", (void *)pptView);

    /* -- [EDIT_TXT]129. GUARD: NULL szPath or pptView -> return ST_ERROR -- */
    if (szPath == NULL || pptView == NULL)
    {
        LOG_ERROR("NULL parameter: szPath=%p pptView=%p",
                  (void *)szPath, (void *)pptView);
        return ST_ERROR;
    }

    *pptView = NULL;

    ptV = (edit_txt_view_t *)malloc(sizeof(*ptV));
    /* -- [EDIT_TXT]130. GUARD: malloc failure for the view struct -> return ST_ERROR -- */
    if (ptV == NULL)
    {
        LOG_ERROR("malloc failed for edit_txt_view_t");
        return ST_ERROR;
    }
    memset(ptV, 0, sizeof(*ptV));

    strncpy(ptV->szPath, szPath, ST_MAX_PATH - 1);
    ptV->szPath[ST_MAX_PATH - 1] = '\0';
    ptV->iSelAnchorLine = -1;
    ptV->bDirty       = ST_FALSE;

    /* -- [EDIT_TXT]131. GUARD: etxt_load failure -> free the view and return ST_ERROR -- */
    if (etxt_load(ptV, szPath) != ST_NO_ERROR)
    {
        LOG_ERROR("failed to load '%s'", szPath);
        free(ptV);
        return ST_ERROR;
    }

    memset(&tDesc, 0, sizeof(tDesc));
    tDesc.szTitle  = "ST4Ever - Edit";
    tDesc.eType    = GUI_WND_EDIT_TXT;
    tDesc.pfnEvent = etxt_event_callback;
    tDesc.pUserCtx = ptV;

    /* -- [EDIT_TXT]132. GUARD: gui_open_window failure -> free lines+view and return ST_ERROR -- */
    if (gui_open_window(&tDesc, &ptV->hWnd) != ST_NO_ERROR)
    {
        LOG_ERROR("gui_open_window failed for '%s'", szPath);
        etxt_free_lines(ptV);
        free(ptV);
        return ST_ERROR;
    }

    /* -- [EDIT_TXT]133. RESULT: view handed back to the caller, opened line count logged -- */
    *pptView = ptV;
    eRet = ST_NO_ERROR;
    LOG_INFO("edit_txt opened '%s' (%d lines)", szPath, ptV->iLineCount);
    return eRet;
}

st_error_t edit_txt_close(edit_txt_view_t **pptView)
{
    edit_txt_view_t *ptV;

    LOG_TRACE("pptView=%p", (void *)pptView);

    /* -- [EDIT_TXT]134. GUARD: NULL pptView -> return ST_ERROR -- */
    if (pptView == NULL)
    {
        LOG_ERROR("NULL parameter: pptView=%p", (void *)pptView);
        return ST_ERROR;
    }
    /* -- [EDIT_TXT]135. GUARD: *pptView already NULL -> idempotent no-op -- */
    if (*pptView == NULL) return ST_NO_ERROR;

    ptV = *pptView;

    /* -- [EDIT_TXT]136. RESULT: close window (backup finalized), free undo ring+lines, clear ptr -- */
    gui_close_window(ptV->hWnd);
    etxt_undo_free_all(ptV);
    etxt_free_lines(ptV);
    free(ptV);
    *pptView = NULL;

    LOG_INFO("edit_txt view closed");
    return ST_NO_ERROR;
}

void edit_txt_set_backup(st_bool_t bEnabled)
{
    /* -- [EDIT_TXT]137. STEP: edit_txt_set_backup updates the global backup-on-open flag -- */
    g_etxt_bBackupEnabled = bEnabled;
    LOG_INFO("edit backup: %s", bEnabled ? "on" : "off");
}

st_bool_t edit_txt_get_backup(void)
{
    /* -- [EDIT_TXT]138. STEP: edit_txt_get_backup returns the current backup-on-open flag -- */
    return g_etxt_bBackupEnabled;
}
