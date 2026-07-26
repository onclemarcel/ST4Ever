/*
 * dir.c - ST4Ever directory tree view
 *
 * UC3.3: lazy-load N-ary tree + flat render list + ASCII tree style
 *        + D2D rendering + keyboard/mouse/scroll/selection.
 *
 * Threading model:
 *   dir_open() runs on the console thread:
 *     1. Allocates dir_view_t and aptFlat, loads root children (one
 *        level, dirs-first then files, file_list_dir() order).
 *     2. Calls gui_open_window() which spawns the window thread and
 *        blocks until the HWND is live (UC3.1 contract).
 *   The window thread calls dir_event_callback() for all GUI events.
 *   The console thread must not touch ptView after gui_open_window()
 *   and before dir_close() (which joins the window thread).
 *
 * ASCII tree (RENDERER_FONT_MONO, 4-char indent per depth level):
 *   ".." row always first.
 *   Each entry: <prefix><indicator><name>
 *   Prefix: depth×4 chars of continuation lines then 4-char connector.
 *   Indicator: "[+] " / "[-] " for dirs, "" for files.
 *
 * File selection (written to ptLineCtx->szSelected on ENTER/SPACE):
 *   Note: write from window thread; UC4+ will add proper locking.
 */

#include "dir.h"
#include "line.h"
#include "gui.h"
#include "trace.h"
#include "file.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef ST_PLATFORM_WINDOWS
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <direct.h>
#  define dir_getcwd _getcwd
#else
#  include <unistd.h>
#  include <dirent.h>
#  include <sys/stat.h>
#  define dir_getcwd getcwd
#endif

/* ------------------------------------------------------------------
 * Colour palette (static to avoid repeated compound-literal allocs)
 * ------------------------------------------------------------------ */

static const renderer_color_t g_dir_clrBg       = {0.09f, 0.09f, 0.14f, 1.0f};
static const renderer_color_t g_dir_clrSel      = {0.20f, 0.30f, 0.65f, 1.0f};
static const renderer_color_t g_dir_clrLastSel  = {0.04f, 0.28f, 0.10f, 1.0f};
static const renderer_color_t g_dir_clrMultiSel = {0.28f, 0.15f, 0.55f, 1.0f};
static const renderer_color_t g_dir_clrDir      = {0.00f, 0.85f, 0.85f, 1.0f};
static const renderer_color_t g_dir_clrFile     = {0.80f, 0.80f, 0.80f, 1.0f};
static const renderer_color_t g_dir_clrDD       = {0.95f, 0.90f, 0.10f, 1.0f};

/* ------------------------------------------------------------------
 * Global CPU Context - there is only one CPU in the ATARI ST
 * ------------------------------------------------------------------ */

 static dir_context_t g_dir_ptCtx = {.ulMagic = 0xCAFEDECA,
                                     .eObject = ST_DIR_CTX};

/* ------------------------------------------------------------------
 * Local Defines
 * ------------------------------------------------------------------ */

#define DIR_REFRESH_MAX_EXP  256  /* max expanded dirs to remember     */
#define SZ_DIR_VIEW_TITLE    "ST4Ever - Dir: %s"
/* ==================================================================
 * Tree node helpers
 * ================================================================== */

/*
 * dir_node_free_tree() - free allocated memory of dir_node_t structure,
 *                        recursively called for the children of the node
 *
 * Parameters:
 *   ptNode [IN] : the node and subsequent children to free
 *   bKeepNode [IN] : keep memory allocation for the first node ?
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - dir_node_load_children() - run when loading a tree
 * - dir_refresh_tree() - run when F5 or 'H' refresh the view (Phase 2)
 * - dir_navigate_to() - run when navigating to new root
 * - dir_open() - run when opening a new 'dir' GUI window
 * - dir_close() - run when closing the view 
 * - itself : this a recursive function
 * 
 */
static void dir_node_free_tree(dir_node_t *ptNode, st_bool_t bKeepNode)
{
    dir_node_t *ptChild;
    dir_node_t *ptNext;

    // No LOG_TRACE - R22: called recursively for each node suppression

    /* silent return when sending an already NULL node here */
    if (ptNode == NULL)
    {
        return;
    }

    /* -- [DIR]45. Free a node tree, including its children recursively -- */
    ptChild = ptNode->ptFirstChild;
    while (ptChild != NULL)
    {
        ptNext = ptChild->ptNextSibling;
        dir_node_free_tree(ptChild, FALSE);
        ptChild = ptNext;
    }
    if (!bKeepNode) mem_free(ptNode, &g_dir_ptCtx.uiFreeObjs[ST_DIR_NODE_T]);
}

/*
 * dir_scan_entry_t / dir_scan_ctx_t - accumulator used while
 * enumerating a directory via file_list_dir(), so that
 * dir_node_load_children() can apply its own directories-first-then-
 * files ordering pass once the (single) filesystem scan completes.
 */
typedef struct dir_scan_entry_s
{
    char      szName[ST_MAX_PATH];
    st_bool_t bIsDir;
} dir_scan_entry_t;

typedef struct dir_scan_ctx_s
{
    dir_scan_entry_t *ptEntries;
    int                iCount;
    int                iCap;
    st_bool_t          bShowHidden;
} dir_scan_ctx_t;

/*
 * dir_scan_cb() - file_list_dir() callback: append one entry to the
 * scan accumulator (grown on demand), filtering '.*' entries per P15.
 *
 * Parameters:
 *   szPath [IN]     : full entry path (unused - dir.c rebuilds its own
 *                     szPath with its "\\" separator convention)
 *   szName [IN]     : entry name (no path)
 *   ptStat [IN]     : pre-filled stat (only bIsDir is used here)
 *   pCtx   [IN/OUT] : dir_scan_ctx_t* accumulator
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - not called directly by name: passed as the pfnCallback of
 *   file_list_dir() in dir_node_load_children(), invoked once per
 *   directory entry
 *
 */
static void dir_scan_cb(const char        *szPath,
                          const char        *szName,
                          const file_stat_t *ptStat,
                          void              *pCtx)
{
    dir_scan_ctx_t   *ptScan;
    dir_scan_entry_t *ptGrown;
    int                iNewCap;

    // No LOG_TRACE - R22: called once per directory entry during a
    // scan, would flood the log.

    (void)szPath;

    ptScan = (dir_scan_ctx_t *)pCtx;

    /* -- [DIR]9. P15: '.*' entries are skipped unless bShowHidden is set -- */
    if (ptScan->bShowHidden == ST_FALSE && szName[0] == '.')
    {
        return;
    }

    if (ptScan->iCount >= ptScan->iCap)
    {
        iNewCap = (ptScan->iCap == 0) ? 64 : ptScan->iCap * 2;
        ptGrown = (dir_scan_entry_t *)realloc(ptScan->ptEntries,
                            (size_t)iNewCap * sizeof(dir_scan_entry_t));
        if (ptGrown == NULL)
        {
            LOG_ERROR("realloc failed for dir_scan_entry_t (cap=%d)",
                      iNewCap);
            return; /* drop this entry, non-fatal */
        }
        ptScan->ptEntries = ptGrown;
        ptScan->iCap      = iNewCap;
    }

    strncpy(ptScan->ptEntries[ptScan->iCount].szName, szName,
            ST_MAX_PATH - 1);
    ptScan->ptEntries[ptScan->iCount].szName[ST_MAX_PATH - 1] = '\0';
    ptScan->ptEntries[ptScan->iCount].bIsDir = ptStat->bIsDir;
    ptScan->iCount++;
}

/*
 * dir_node_load_children() - Scan the filesystem and attach children.
 *
 * Performs two passes: directories first, then files.  Within each
 * pass, entries are appended in file_list_dir() enumeration order
 * (OS-dependent; NTFS: typically alphabetical).  Sets
 * ptNode->bChildrenLoaded = ST_TRUE on return.
 *
 * Parameters:
 *   ptNode [IN]      : pointer to the node to load
 *   bShowHidden [IN] : optionally show/hide files/dirs beginning with '.'
 *
 * Returns:
 *   ST_NO_ERROR if successful, ST_ERROR if an error occurs
 *
 * A scan error (access denied, path not found) is non-fatal: the node
 * is marked loaded with zero children and ST_NO_ERROR is returned.
 *
 * This helper is currently called by:
 * - dir_refresh_tree() - run when F5 or 'H' refresh the view (phase 3)
 * - dir_reexpand_path() - run while re-expanding a path after refresh
 * - dir_navigate_to()  - run when navigating to a new root folder
 * - dir_activate_sel() - run when expanding a node
 * - dir_open() - run when opening the root children
 *
 */
static st_error_t dir_node_load_children(dir_node_t *ptNode,
                                          st_bool_t   bShowHidden)
{
    dir_node_t     *ptLast;
    dir_node_t     *ptChild;
    dir_scan_ctx_t  tScan;
    int             iPass;
    int             i;
    int             iPathLen;

    LOG_TRACE("ptNode=%p - bShowHidden=%d", (void*)ptNode, bShowHidden);

    /* -- [DIR]48. A NULL node returns an error -- */
    if (ptNode == NULL)
    {
        LOG_ERROR("ptNode is NULL");
        return ST_ERROR;
    }

    ptLast = NULL;
    memset(&tScan, 0, sizeof(tScan));
    tScan.bShowHidden = bShowHidden;

    /* -- [DIR]49. Access denied or empty entries leaves the GUI empty -- */
    if (file_list_dir(ptNode->szPath, ST_TRUE, dir_scan_cb, &tScan)
        != ST_NO_ERROR)
    {
        free(tScan.ptEntries);
        ptNode->bChildrenLoaded = ST_TRUE;
        return ST_NO_ERROR; /* access denied or no entries — non-fatal */
    }

    /* -- [DIR]35. Two-pass scan lists directories before files -- */
    /* Two passes: 0 = dirs, 1 = files */
    for (iPass = 0; iPass < 2; iPass++)
    {
        for (i = 0; i < tScan.iCount; i++)
        {
            if (iPass == 0 && !tScan.ptEntries[i].bIsDir) continue;
            if (iPass == 1 &&  tScan.ptEntries[i].bIsDir) continue;

            ptChild = (dir_node_t*)mem_alloc(ST_DIR_NODE_T, 1,
                                       &g_dir_ptCtx.uiAllocObjs[ST_DIR_NODE_T]);
            if (ptChild == NULL)
            {
                free(tScan.ptEntries);
                ptNode->bChildrenLoaded = ST_TRUE;
                return ST_ERROR;
            }

            /* -- [DIR]46. Entries with path too long are skipped -- */
            strncpy(ptChild->szName, tScan.ptEntries[i].szName,
                    ST_MAX_PATH - 1);
            iPathLen = snprintf(ptChild->szPath, ST_MAX_PATH,
                                "%s\\%s",
                                ptNode->szPath, tScan.ptEntries[i].szName);
            if (iPathLen < 0 || iPathLen >= (int)ST_MAX_PATH)
            {
                /* Resulting path too long: skip this entry */
                dir_node_free_tree(ptChild, ST_FALSE);
                continue;
            }
            ptChild->bIsDir   = tScan.ptEntries[i].bIsDir;
            ptChild->ptParent = ptNode;
            ptChild->iDepth   = ptNode->iDepth + 1;

            if (ptNode->ptFirstChild == NULL)
                ptNode->ptFirstChild = ptChild;
            else
                ptLast->ptNextSibling = ptChild;
            ptLast = ptChild;
        }
    }

    free(tScan.ptEntries);
    ptNode->bChildrenLoaded = ST_TRUE;
    return ST_NO_ERROR;
}

/*
 * dir_collect_expanded() - DFS walk: collect szPath of every expanded dir.
 *
 * Called before reloading the tree so we can restore expansion state.
 * Only expanded dirs (bExpanded==ST_TRUE) with loaded children are stored.
 *
 * Parameters:
 *   ptNode    [IN]   : pointer to the node to load
 *   aaszPaths [IN/OUT]  : arrays of expanded paths
 *   piCount   [IN/OUT]  : number of expanded paths
 *   iMaxPaths [IN]   : Max expanded paths to collect -  DIR_REFRESH_MAX_EXP
 *
 * Returns:
 *  void - None
 *
 * This helper is currently called by:
 * - dir_refresh_tree() - run when F5 or 'H' refreshes the children (Phase 1)
 * - itself : this a recursive function
 */
static void dir_collect_expanded(dir_node_t *ptNode,
                                   char       (*aaszPaths)[ST_MAX_PATH],
                                   int        *piCount,
                                   int         iMaxPaths)
{
    dir_node_t *ptChild;

    // No LOG_TRACE - R22: recursive function

    /* -- [DIR]51. Do nothing in case of NULL parameter or negative iMaxPaths -- */
    if (ptNode == NULL || aaszPaths == NULL
    ||  piCount == NULL || iMaxPaths <= 0)
    {
        return;
    }

    /* -- [DIR]52. Collect the already expanded directories -- */
    for (ptChild = ptNode->ptFirstChild;
         ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        if (!ptChild->bIsDir || !ptChild->bExpanded
        ||  !ptChild->bChildrenLoaded)
        {
            continue;
        }

        if (*piCount < iMaxPaths)
        {
            strncpy(aaszPaths[*piCount], ptChild->szPath, ST_MAX_PATH - 1);
            aaszPaths[*piCount][ST_MAX_PATH - 1] = '\0';
            (*piCount)++;
        }

        /* Recurse into expanded subtrees */
        dir_collect_expanded(ptChild, aaszPaths, piCount, iMaxPaths);
    }
}

/*
 * dir_reexpand_path() - Navigate the refreshed tree and expand one path.
 *
 * Splits szPath into components relative to ptRoot->szPath and walks
 * down the tree, loading children and setting bExpanded=ST_TRUE at
 * each level.  Silently stops if a component is not found (the dir
 * was deleted or renamed during the refresh).
 *
 * Parameters:
 *   ptRoot      [IN] : root of the freshly reloaded tree to walk
 *   szPath      [IN] : absolute path (under ptRoot->szPath) to re-expand
 *   bShowHidden [IN] : forwarded to dir_node_load_children() for any
 *                      lazy-load triggered while walking down
 *
 * Returns:
 *   Void - None
 * 
 * This helper is currently called by:
 * - dir_refresh_tree() - run when F5 or 'H' refreshes the children (Phase 4)
 *
 */
static void dir_reexpand_path(dir_node_t *ptRoot,
                                const char *szPath,
                                st_bool_t   bShowHidden)
{
    const char *pRel;
    const char *pStart;
    const char *pSep;
    char        szComp[ST_MAX_PATH];
    size_t      uiLen;
    dir_node_t *ptNode;
    dir_node_t *ptChild;

    // No LOG_TRACE - R22 : only called by one caller, already tracing the path

    /* -- [DIR]53. dir_reexpand_path rejects a NULL ptRoot or szPath -- */
    if (ptRoot == NULL || szPath == NULL) return;

    uiLen = strlen(ptRoot->szPath);
    if (strncmp(szPath, ptRoot->szPath, uiLen) != 0) return;

    pRel = szPath + uiLen;
    if (*pRel == '/' || *pRel == '\\') pRel++;

    ptNode = ptRoot;
    pStart = pRel;

    /* -- [DIR]54. Reexpand the previously saved nodes -- */
    while (*pStart != '\0')
    {
        /* Advance to next path separator or end */
        pSep = pStart;
        while (*pSep != '\0' && *pSep != '/' && *pSep != '\\')
        {
            pSep++;
        }

        uiLen = (size_t)(pSep - pStart);
        if (uiLen == 0 || uiLen >= ST_MAX_PATH)
        {
            break;
        }

        memcpy(szComp, pStart, uiLen);
        szComp[uiLen] = '\0';

        /* Find child with matching name */
        ptChild = NULL;
        for (ptChild = ptNode->ptFirstChild;
             ptChild != NULL;
             ptChild = ptChild->ptNextSibling)
        {
            if (ptChild->bIsDir && strcmp(ptChild->szName, szComp) == 0)
            {
                break;
            }
        }

        if (ptChild == NULL) break; /* dir deleted or renamed */

        if (ptChild->bChildrenLoaded == ST_FALSE)
        {
            dir_node_load_children(ptChild, bShowHidden);
        }
        ptChild->bExpanded = ST_TRUE;

        ptNode = ptChild;
        pStart = (*pSep != '\0') ? pSep + 1 : pSep;
    }
}

/*
 * dir_refresh_tree() - Reload root children while preserving expansion state.
 *
 * Phase 1: collect all currently expanded paths (DFS).
 * Phase 2: reload root's direct children (frees old tree).
 * phase 3: rescan the node from disk
 * Phase 4: re-expand each saved path by navigating the new tree.
 *
 * Expanded dirs that no longer exist after the reload are silently
 * ignored (dir_reexpand_path is a no-op when a component is missing).
 * 
 * Parameters:
 *   ptView [IN] : the GUI view on which the tree should be refreshed
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - dir_handle_key() - run when F5 or 'H'/'h' is pressed
 *
 */
static void dir_refresh_tree(dir_view_t *ptView)
{
    static char aaszExpanded[DIR_REFRESH_MAX_EXP][ST_MAX_PATH];
    int         iExpCount;
    int         iIdx;
    dir_node_t *ptNode;

    LOG_TRACE("ptView=%p", (void*)ptView);
    
    if (ptView == NULL || ptView->ptRoot == NULL)
    {
        return;
    }

    ptNode = ptView->ptRoot;

    /* -- [DIR]37. Apply a 4-steps: collect / free / reload / re-expand strategy -- */
    /* Phase 1: save expanded paths */
    iExpCount = 0;
    dir_collect_expanded(ptNode, aaszExpanded, &iExpCount, DIR_REFRESH_MAX_EXP);

    /* Phase 2: Free Node tree et reset ptNode for a new scan*/
    dir_node_free_tree(ptNode, ST_TRUE);
    ptNode->ptFirstChild    = NULL;
    ptNode->bChildrenLoaded = ST_FALSE;

    /* Phase 3: Rescan the node */
    dir_node_load_children(ptNode, ptView->bShowHidden);

    /* Phase 4: re-expand previously expanded dirs */
    for (iIdx = 0; iIdx < iExpCount; iIdx++)
    {
        dir_reexpand_path(ptNode, aaszExpanded[iIdx], ptView->bShowHidden);
    }
}

/* ==================================================================
 * Flat list
 * ================================================================== */
/*
 * dir_flat_rebuild() - Rebuilds the flat render list with depth-first 
 *                      recursion ().
 *
 * Parameters:
 *   ptView       [IN/OUT] : view whose aptFlat[]/iFlatCount is appended to
 *   ptNode       [IN]     : node to visit (root is called with iDepth=-1
 *                           so the root itself is skipped, not recorded)
 *   iDepth       [IN]     : depth of ptNode in the tree (0 = root's child)
 *   bLastSibling [IN]     : ST_TRUE if ptNode is the last child of its parent
 *   uiLastMask   [IN]     : bit i set = ancestor at depth i was a last child
 *                           (used by dir_build_prefix for continuation bars)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_open() - run GUI is open on root node
 *  - dir_navigate_to() - run when navigating to new root
 *  - dir_activate_sel() - run when a folder is selected for expand/collapse
 *  - dir_handle_key() - run when F5 or 'H'/'h' is pressed
 *      
 */
static void dir_flat_rebuild(dir_view_t *ptView,
                             dir_node_t *ptNode,
                             int         iDepth,
                             st_bool_t   bLastSibling,
                             st_u32_t    uiLastMask)
{
    dir_node_t       *ptChild;
    dir_node_t       *ptLastChild;
    dir_flat_entry_t *ptEntry;
    st_u32_t          uiChildMask;

    LOG_TRACE("ptView=%p & ptNode=%p", (void*)ptView, (void*)ptNode);
    
    /* -- [DIR]36. Log an error when parameter is NULL -- */
	if (ptView == NULL || ptView->aptFlat == NULL || ptNode == NULL)
	{
		LOG_ERROR("NULL Parameter ptView=%p, ptNode=%p", (void*)ptView,
														 (void*)ptNode);
		return;
	}

    /* -- [DIR]47. Log an error when max size if reached in flat rendering array -- */
	if (ptView->iFlatCount >= DIR_FLAT_MAX) 
	{
		LOG_ERROR("Max flat entries for rendering is reached");
		return;
	}

    /* -- [DIR]55. recursively walks the expanded tree in depth-first order -- */
    /* Add to flat list — skip root node itself (depth == -1) */
    if (iDepth >= 0)
    {
        ptEntry               = &ptView->aptFlat[ptView->iFlatCount];
        ptEntry->ptNode       = ptNode;
        ptEntry->iDepth       = iDepth;
        ptEntry->bLastSibling = bLastSibling;
        ptEntry->uiLastMask   = uiLastMask;
        ptView->iFlatCount++;
    }

    /* Recurse only into expanded dirs with loaded children */
    if (!ptNode->bIsDir
    ||  ptNode->bExpanded      == ST_FALSE
    ||  ptNode->bChildrenLoaded == ST_FALSE)
    {
        return;
    }

    /* Find last child (needed for bLastSibling flag) */
    ptLastChild = NULL;
    for (ptChild = ptNode->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        ptLastChild = ptChild;
    }
    if (ptLastChild == NULL) return;

    /*
     * uiLastMask for children: set bit at current depth if this node
     * is last (means no vertical continuation line from this level).
     */
    if (iDepth >= 0)
    {
        uiChildMask = uiLastMask
                    | (bLastSibling ? (1u << (unsigned)iDepth) : 0u);
    }
    else
    {
        uiChildMask = 0u; /* root has no depth bit */
    }

    for (ptChild = ptNode->ptFirstChild; ptChild != NULL;
         ptChild = ptChild->ptNextSibling)
    {
        dir_flat_rebuild(ptView,
                             ptChild,
                             iDepth + 1,
                             (st_bool_t)(ptChild == ptLastChild),
                             uiChildMask);
    }
}


/* ==================================================================
 * ASCII prefix generation
 * ================================================================== */
/*
 * dir_build_prefix() - Build the ASCII tree prefix for a flat entry.
 *
 * Examples of ASCII Tree connector:
 *   - for a file into a folder "|       +-- "  (8 + 4 = 12 chars)
 *   - for the last file =>     "|       +-- "  (12 chars before name)
 *   - for a root entry : 		"+-- "          (4 chars before name)
 *
 * Parameters:
 *   ptEntry [IN]  : flat entry (iDepth/bLastSibling/uiLastMask) to render
 *   szBuf   [OUT] : buffer receiving the NUL-terminated prefix string
 *   uiMax   [IN]  : size of szBuf in bytes
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_render() - run during the GUI rendering of the flat entries
 *
 */
static void dir_build_prefix(const dir_flat_entry_t *ptEntry,
                               char                   *szBuf,
                               size_t                  uiMax)
{
    int i;

    szBuf[0] = '\0';

    // No LOG_TRACE - R22: called by renderering function

    /* -- [DIR]50. Add an ASCII continuous line for files in depths -- */
    for (i = 0; i < ptEntry->iDepth; i++)
    {
        if (ptEntry->uiLastMask & (1u << (unsigned)i))
            strncat(szBuf, "    ", uiMax - strlen(szBuf) - 1);
        else
            strncat(szBuf, "|   ", uiMax - strlen(szBuf) - 1);
    }

    /* -- [DIR]56. Add an ASCII tree connector prefix per flat entry -- */
    if (ptEntry->bLastSibling)
        strncat(szBuf, "\\-- ", uiMax - strlen(szBuf) - 1);
    else
        strncat(szBuf, "+-- ", uiMax - strlen(szBuf) - 1);
}

/* ==================================================================
 * Path helpers
 * ================================================================== */
/*
 * dir_get_parent_path() - Compute the parent directory of szPath.
 *
 * Parameters:
 *   szPath [IN]  : path to compute the parent of
 *   szOut  [OUT] : buffer receiving the NUL-terminated parent path
 *   uiMax  [IN]  : size of szOut in bytes
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_navigate_up() - run when navigating to parent dir
 *
 */
 
static void dir_get_parent_path(const char *szPath,
                                  char       *szOut,
                                  size_t      uiMax)
{
    char  *pLastSep;
    char  *p;
    size_t uiLen;

    // No LOG_TRACE - R22: only called once by its parent, tracing the call

    strncpy(szOut, szPath, uiMax - 1);
    szOut[uiMax - 1] = '\0';

    /* -- [DIR]57. Compute the parent directory -- */
    /* Strip trailing separator */
    uiLen = strlen(szOut);
    while (uiLen > 1
    &&    (szOut[uiLen - 1] == '/' || szOut[uiLen - 1] == '\\'))
    {
        szOut[--uiLen] = '\0';
    }

    /* Find last separator */
    pLastSep = NULL;
    for (p = szOut; *p != '\0'; p++)
    {
        if (*p == '/' || *p == '\\') pLastSep = p;
    }

    if (pLastSep == NULL) return; /* already at root */

    /* -- [DIR]58. drive-root (C:\) and Unix-root (/) special cases -- */
#ifdef ST_PLATFORM_WINDOWS
    /* "C:\folder" → "C:\" — keep trailing separator at drive root */
    if (pLastSep == szOut + 2 && szOut[1] == ':')
    {
        szOut[3] = '\0'; /* keep "C:\" */
        return;
    }
#endif

    if (pLastSep == szOut)
    {
        szOut[1] = '\0'; /* Unix root "/" */
        return;
    }

    *pLastSep = '\0';
}

/* ==================================================================
 * Navigation / selection helpers  (called from window thread)
 * ================================================================== */
/*
 * dir_compute_visible_rows() - Compute the number of visible rows
 *
 * Parameters:
 *   ptView [IN/OUT] : The view from which visible rows are calculated
 *
 * Returns:
 *   st_u32_t : the number of visible rows in current ptView
 *
 * This helper is currently called by:
 *  - dir_compute_max_scrollable_rows() - run on computation of scrollable rows
 *  - dir_scroll_to_sel() - run when navigating UP/DOWN
 *  - dir_render() - run on each GUI view repaint
 *  - dir_handle_key() - run on PAGE_UP/PAGE_DOWN key pressed
 *
 */
static st_u32_t dir_compute_visible_rows(dir_view_t *ptView)
{
    int iVisRows;

    // No LOG_TRACE - R22: called by renderering function

    /* -- [DIR]79. Log an error in case of NULL Parameter -- */
    if (ptView == NULL)
    {
        LOG_ERROR("NULL parameter");
        return 0;
    }

    /* -- [DIR]66. Check for division by zero -- */
    if (ptView->iCellH == 0)
    {
        LOG_ERROR("iCellH is zero before use in division");
        return 0;
    }

    /* -- [DIR]80. Compute number of visible rows from view cells height -- */
    iVisRows   = ptView->iWndHeight / ptView->iCellH;
    if (iVisRows < 1) iVisRows = 1;
    return iVisRows;
}

/*
 * dir_compute_max_scrollable_rows() - Compute the maximum scrollable rows
 *                                     from the currently visible rows and
 *                                     the flat entries coount to be rendered
 *
 * Parameters:
 *   ptView [IN/OUT] : The view from which visible rows are calculated
 *
 * Returns:
 *   st_u32_t : the max number of reachable rows by scrolling
 *
 * This helper is currently called by:
 *  - dir_scroll_clamp_min_max() - run when clamping the scroll offset
 *  - dir_handle_key() - run on END key pressed
 *
 */
static st_u32_t dir_compute_max_scrollable_rows(dir_view_t *ptView)
{
    int iMaxScroll;
    
    LOG_TRACE("ptView=%p", (void*)ptView);

    /* -- [DIR]81. Log an error in case of NULL Parameter -- */
    if (ptView == NULL)
    {
        LOG_ERROR("NULL parameter");
        return 0;
    }

    /* -- [DIR]82. Compute the maximum scrollable rows from visible rows -- */
    iMaxScroll = ptView->iFlatCount + 1 - dir_compute_visible_rows(ptView);
    if (iMaxScroll < 0) iMaxScroll = 0;
    return iMaxScroll;
}

/*
 * dir_scroll_clamp_min_max() - Clamp min and max scroll value
 *
 * Parameters:
 *   ptView [IN/OUT] : The view from which visible rows are calculated
 *
 * Returns:
 *   void - None
 *
 * This helper is currently called by:
 *  - dir_scroll_to_sel() - run when navigating UP/DOWN
 *  - dir_handle_key() - run on PAGE_UP/PAGE_DOWN key pressed
 *  - dir_handle_scroll() - run on mouse scrolls
 *
 */
static void dir_scroll_clamp_min_max(dir_view_t *ptView)
{
    int iMaxScroll = dir_compute_max_scrollable_rows(ptView);
    
    LOG_TRACE("ptView=%p", (void*)ptView);

    /* -- [DIR]83. Log an error in case of NULL Parameter -- */
    if (ptView == NULL)
    {
        LOG_ERROR("NULL parameter");
        return;
    }

    /* -- [DIR]84. Clamp min/max scroll offsets in ptView structure -- */
    if (ptView->iScrollOffset > iMaxScroll) ptView->iScrollOffset = iMaxScroll;
    if (ptView->iScrollOffset < 0)          ptView->iScrollOffset = 0;
}

/*
 * dir_scroll_to_sel() - Scroll just enough to keep iSelectedFlat visible.
 *
 * Parameters:
 *   ptView [IN/OUT] : view whose iScrollOffset is adjusted in place
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_activate_sel() - run when expanding/collapsing the selected dir
 *  - dir_handle_key() - run on UP/DOWN/PAGE_UP/PAGE_DOWN key pressed
 *
 */
static void dir_scroll_to_sel(dir_view_t *ptView)
{
    int iSelRow;
    int iVisRows   = dir_compute_visible_rows(ptView);

    LOG_TRACE("ptView=%p", (void*)ptView);

    /* -- [DIR]60. Log an error on NULL parameter -- */
    if (ptView == NULL) 
	{
		LOG_ERROR("NULL Parameter");
		return;
	}

    /* Convert iSelectedFlat to row index */
    iSelRow = (ptView->iSelectedFlat == DIR_FLAT_PARENT_SELECTED) ? 0
                                          : ptView->iSelectedFlat + 1;

    /* -- [DIR]61. iScrollOffset up or down just enough to keep the selected row visible -- */
    if (iSelRow < ptView->iScrollOffset)
    {
        ptView->iScrollOffset = iSelRow;
    }
    else if (iSelRow >= ptView->iScrollOffset + iVisRows)
    {
        ptView->iScrollOffset = iSelRow - iVisRows + 1;
    }

    dir_scroll_clamp_min_max(ptView);
}

/* ==================================================================
 * Navigation History helpers
 * ================================================================== */
/*
 * dir_nav_history_push() - Push szNewPath onto the navigation history
 *                           (P10), truncating forward entries.
 *
 * If the history is full, the oldest entry is evicted (ring shifted
 * left by one).
 *
 * Parameters:
 *   ptView    [IN/OUT] : view whose aszNavHistory[]/iNavHistHead/
 *                         iNavHistCount are updated in place
 *   szNewPath [IN]     : path to push as the new history head
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_navigate_up() - run when navigating to the parent dir ("..")
 *
 */
static void dir_nav_history_push(dir_view_t *ptView, const char *szNewPath)
{
    int iNewHead;
    int i;

    // No LOG_TRACE - R22: Called only once by parent, already tracing the call

    /* Truncate forward history beyond current head */
    iNewHead = ptView->iNavHistHead + 1;

    /* -- [DIR]39. Appends a new path to the navigation history -- */
    if (iNewHead >= DIR_NAV_HIST_MAX)
    {
        /* Evict oldest entry (shift the ring left by one) */
        for (i = 0; i < DIR_NAV_HIST_MAX - 1; i++)
        {
            strncpy(ptView->aszNavHistory[i],
                    ptView->aszNavHistory[i + 1], ST_MAX_PATH - 1);
            ptView->aszNavHistory[i][ST_MAX_PATH - 1] = '\0';
        }
        iNewHead = DIR_NAV_HIST_MAX - 1;
    }

    strncpy(ptView->aszNavHistory[iNewHead], szNewPath, ST_MAX_PATH - 1);
    ptView->aszNavHistory[iNewHead][ST_MAX_PATH - 1] = '\0';
    ptView->iNavHistHead  = iNewHead;
    ptView->iNavHistCount = iNewHead + 1;
}

/*
 * dir_navigate_to() - Replace the view's tree root with szNewPath.
 *
 * Allocates a new root node and loads its children before freeing the
 * old tree, so ptView->ptRoot stays valid throughout. Resets the flat
 * render list, scroll and selection state, and updates the window
 * title (R18).
 *
 * Parameters:
 *   ptView    [IN/OUT] : view whose root/flat-list/selection are reset
 *   szNewPath [IN]     : new root path to navigate to
 *   hWnd      [IN]     : window handle, forwarded to gui_set_title()
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_navigate_up() - run when navigating to the parent dir ("..")
 *  - dir_handle_key() - run on ALT+LEFT/RIGHT (P10 navigation history)
 *
 */
static void dir_navigate_to(dir_view_t  *ptView,
                              const char  *szNewPath,
                              gui_window_t hWnd)
{
    dir_node_t *ptNewRoot;
	char        szTitle[ST_MAX_PATH + 32];

    LOG_TRACE("ptView=%p to %s", (void*)ptView, szNewPath);

    /* -- [DIR]38. Navigates the tree root to a new path and free the old tree -- */
    ptNewRoot = (dir_node_t*)mem_alloc(ST_DIR_NODE_T, 1,
                                        &g_dir_ptCtx.uiAllocObjs[ST_DIR_NODE_T]);
    if (ptNewRoot == NULL)
    {
        // LOG_ERROR managed by mem_alloc()
        return;
    }

    strncpy(ptNewRoot->szPath, szNewPath, ST_MAX_PATH - 1);
    strncpy(ptNewRoot->szName, szNewPath, ST_MAX_PATH - 1);
    ptNewRoot->bIsDir          = ST_TRUE;
    ptNewRoot->bExpanded       = ST_TRUE;
    ptNewRoot->bChildrenLoaded = ST_FALSE;
    ptNewRoot->iDepth          = -1;

    dir_node_load_children(ptNewRoot, ptView->bShowHidden);

    /* Free old tree only after new one is ready */
    dir_node_free_tree(ptView->ptRoot, ST_FALSE);
    ptView->ptRoot = ptNewRoot;

    strncpy(ptView->szRootPath, szNewPath, ST_MAX_PATH - 1);
    ptView->szRootPath[ST_MAX_PATH - 1] = '\0';

    ptView->iFlatCount    = 0;
    ptView->iScrollOffset = 0;
    ptView->iSelectedFlat = DIR_FLAT_PARENT_SELECTED;
    dir_flat_rebuild(ptView, ptView->ptRoot, -1, ST_FALSE, 0u);

   	/* -- [DIR]59. Sets the window title to 'ST4Ever - Dir: <root path>' (R18) -- */
	snprintf(szTitle, sizeof(szTitle), SZ_DIR_VIEW_TITLE, ptView->szRootPath);
    gui_set_title(hWnd, szTitle);
}

/*
 * dir_navigate_up() - Navigate to the parent of the current root ("..").
 *
 * Parameters:
 *   ptView [IN/OUT] : view to navigate; unchanged if already at root
 *   hWnd   [IN]     : window handle forwarded to dir_navigate_to()
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_activate_sel() - run when ENTER Key on ".."
 */
static void dir_navigate_up(dir_view_t *ptView, gui_window_t hWnd)
{
    char szParent[ST_MAX_PATH];

    LOG_TRACE("ptView=%p", (void*)ptView);

    /* -- [DIR]62. Computes the parent path and navigates up, unless already at the root -- */
    dir_get_parent_path(ptView->szRootPath, szParent, sizeof(szParent));
    if (strcmp(szParent, ptView->szRootPath) == 0)
        return; /* already at filesystem root */

    dir_nav_history_push(ptView, szParent);
    dir_navigate_to(ptView, szParent, hWnd);

    LOG_INFO("dir: navigated up to '%s' (%d entries)",
             szParent, ptView->iFlatCount);
}

/*
 * dir_is_multi_sel() - Report whether szPath is in the multi-selection set.
 *
 * Parameters:
 *   ptView [IN] : view whose aszMultiSel[]/iMultiSelCount is searched
 *   szPath [IN] : path to look up
 *
 * Returns:
 *   ST_TRUE  if szPath is currently multi-selected
 *   ST_FALSE otherwise
 *
 * This helper is currently called by:
 *  - dir_render() - run on each rendering call (e.g. Repaint event)
 */
static st_bool_t dir_is_multi_sel(const dir_view_t *ptView, const char *szPath)
{
    int i;

    // No LOG_TRACE - R22: called by renderering function

    /* -- [DIR]63. Reports whether szPath is currently in the multi-selection set -- */
    for (i = 0; i < ptView->iMultiSelCount; i++)
    {
        if (strcmp(ptView->aszMultiSel[i], szPath) == 0)
            return ST_TRUE;
    }
    return ST_FALSE;
}

/*
 * dir_toggle_multi_sel() - Add szPath to the multi-selection set (P14),
 *                          or remove it if already present.
 *
 * Parameters:
 *   ptView [IN/OUT] : view whose aszMultiSel[]/iMultiSelCount is updated
 *   szPath [IN]     : path to add or remove
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_handle_key() - run on CTRL+SPACE (P14 multi-selection toggle)
 *
 */
static void dir_toggle_multi_sel(dir_view_t *ptView, const char *szPath)
{
    int i;
    int j;

    LOG_TRACE("ptView=%p - Toggle on %s", (void*)ptView, szPath);

    /* -- [DIR]40. Adds szPath to the multi-selection set, or removes it if already present -- */
    for (i = 0; i < ptView->iMultiSelCount; i++)
    {
        if (strcmp(ptView->aszMultiSel[i], szPath) == 0)
        {
            /* Remove by shifting remaining entries down */
            for (j = i; j < ptView->iMultiSelCount - 1; j++)
            {
                strncpy(ptView->aszMultiSel[j],
                        ptView->aszMultiSel[j + 1], ST_MAX_PATH - 1);
                ptView->aszMultiSel[j][ST_MAX_PATH - 1] = '\0';
            }
            ptView->iMultiSelCount--;
            return;
        }
    }


    /* -- [DIR]85. Multi-selection is limited to DIR_MULTI_SEL_MAX -- */
    if (ptView->iMultiSelCount < DIR_MULTI_SEL_MAX)
    {
        strncpy(ptView->aszMultiSel[ptView->iMultiSelCount],
                szPath, ST_MAX_PATH - 1);
        ptView->aszMultiSel[ptView->iMultiSelCount][ST_MAX_PATH - 1] = '\0';
        ptView->iMultiSelCount++;
    }
}

/*
 * dir_commit_file_selection() - Commit a file selection to the console
 *                                + last-selected indicator (P11).
 *
 * Shared by dir_activate_sel()'s ENTER path and dir_handle_key()'s
 * SPACE path. A no-op if no 'dir' console command is currently running
 * (bIsLineRunning == ST_FALSE, e.g. this view outlived its console
 * command).
 *
 * Parameters:
 *   ptView [IN/OUT] : view whose szLastSelected is updated
 *   ptNode [IN]     : file node being selected
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_activate_sel() - run on ENTER over a file entry
 *  - dir_handle_key() - run on SPACE over a file entry
 *
 */
static void dir_commit_file_selection(dir_view_t       *ptView,
                                      const dir_node_t *ptNode)
{
    if (!ptView->bIsLineRunning) return;

    LOG_TRACE("ptView=%p - ptNode=%p", (void*)ptView, (void*)ptNode);

    /* -- [DIR]31. Writes the selected file path to the console selection -- */
    line_set_selected(ptNode->szPath);
    strncpy(ptView->szLastSelected, ptNode->szPath, ST_MAX_PATH - 1);
    ptView->szLastSelected[ST_MAX_PATH - 1] = '\0';
    LOG_INFO("dir: selected '%s'", ptNode->szPath);
}

/*
 * dir_activate_sel() - Activate the currently selected row.
 *
 * Dispatches on the kind of row currently selected (ptView->
 * iSelectedFlat): the ".." row navigates to the parent dir, a
 * directory entry expands/collapses (subject to eType forcing one
 * direction only), a file entry commits the selection to the console
 * (P11) unless eType requests a collapse/expand (LEFT/RIGHT on a
 * file is a no-op). A no-op if nothing is selected.
 *
 * Parameters:
 *   ptView [IN/OUT] : view acted upon
 *   hWnd   [IN]     : window handle, forwarded to dir_navigate_up()
 *   eType  [IN]     : DIR_SELECT_TOGGLE/COLLAPSE/EXPAND - requested
 *                      direction for a directory entry
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_handle_click() - run on left-click over a directory entry
 *  - dir_handle_key() - run on ENTER/LEFT/RIGHT
 *
 */
static void dir_activate_sel(dir_view_t *ptView, gui_window_t hWnd,
												dir_selection_type_t eType)
{
    dir_flat_entry_t *ptEntry;
    dir_node_t       *ptNode;

    LOG_TRACE("ptView=%p - eType=%d", (void*)ptView, eType);

    /* -- [DIR]64. 'nothing selected' logs an error, should not happen -- */
    if (ptView->iSelectedFlat == DIR_FLAT_NOT_SELECTED) 
	{
        LOG_ERROR("iSelectedFlat is 'Not Selected'");
        return; /* nothing selected */
	}

    /* -- [DIR]10. ".." row navigates to the parent directory -- */
    if (ptView->iSelectedFlat == DIR_FLAT_PARENT_SELECTED)
    {
        dir_navigate_up(ptView, hWnd);
        return;
    }

    ptEntry = &ptView->aptFlat[ptView->iSelectedFlat];
    ptNode  = ptEntry->ptNode;

    /* -- [DIR]11. directory entry toggles expand/collapse -- */
    if (ptNode->bIsDir)
    {
        if (ptNode->bExpanded == ST_TRUE) 
        {
            if (eType != DIR_SELECT_EXPAND) 
				ptNode->bExpanded = ST_FALSE;
        }
        else
        {
            if (eType != DIR_SELECT_COLLAPSE)
			{
				if (ptNode->bChildrenLoaded == ST_FALSE)
				{
					dir_node_load_children(ptNode, ptView->bShowHidden);
				}
				ptNode->bExpanded = ST_TRUE;
			}
        }
        ptView->iFlatCount = 0;
        dir_flat_rebuild(ptView, ptView->ptRoot, -1, ST_FALSE, 0u);
        dir_scroll_to_sel(ptView);
    }
    else
    {
        /* -- [DIR]12. file entry commits selection (P11) -- */
        /* File: update console selection (mutex-safe, UC4.3) */
        if (eType != DIR_SELECT_COLLAPSE 	// LEFT Key
		    && eType != DIR_SELECT_EXPAND)  // RIGHT Key
		{
			dir_commit_file_selection(ptView, ptNode);
		}
    }
}

/* ==================================================================
 * Rendering
 * ================================================================== */
/*
 * dir_render() - Redraw the whole dir view (D2D).
 *
 * Draws the visible window of the flat entry list (".." row first),
 * one row per RENDERER_FONT_MONO cell height, layering three optional
 * backgrounds per row (P11 last-committed selection in green, P14
 * multi-selection in purple, keyboard cursor in blue) under the
 * ASCII-tree-prefixed name. A no-op if the renderer isn't created yet.
 *
 * Parameters:
 *   ptView [IN] : view to render
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_event_callback() - run on GUI_EVT_PAINT
 *
 */
static void dir_render(dir_view_t *ptView)
{
    renderer_rect_t   tRect;
    char              szLine[ST_MAX_PATH + 320]; /* prefix+deco+name */
    char              szPrefix[256];
    int               iRow;
    int               iVisRows = dir_compute_visible_rows(ptView);
    int               iTotalRows;
    int               iY;
    int               iEntryIdx;
    st_bool_t         bSelected;
    st_bool_t         bLastSel;
    dir_flat_entry_t *ptEntry;

    // No LOG_TRACE - R22: The renderering function is called on every repaint

    /* -- [DIR]65. A NULL hRenderer (D2D creation failure) leads to an error -- */
    if (ptView->hRenderer == NULL) 
    {
        LOG_ERROR("Renderer is not initialized");
        return;
    }

    renderer_begin_draw(ptView->hRenderer, &g_dir_clrBg);

    iTotalRows = ptView->iFlatCount + 1;
    
    /* -- [DIR]86. Send all the visible rows to the GUI renderer -- */
    for (iRow = ptView->iScrollOffset;
         iRow < iTotalRows
         && (iRow - ptView->iScrollOffset) < iVisRows;
         iRow++)
    {
        iY        = (iRow - ptView->iScrollOffset) * ptView->iCellH;
        bSelected = ST_FALSE;
        bLastSel  = ST_FALSE;

        if (iRow == 0 && ptView->iSelectedFlat == -1)
            bSelected = ST_TRUE;
        else if (iRow > 0 && ptView->iSelectedFlat == (iRow - 1))
            bSelected = ST_TRUE;

        /* P11: secondary background for last committed selection */
        if (iRow > 0 && ptView->szLastSelected[0] != '\0')
        {
            ptEntry = &ptView->aptFlat[iRow - 1];
            if (strcmp(ptEntry->ptNode->szPath,
                       ptView->szLastSelected) == 0)
            {
                bLastSel = ST_TRUE;
            }
        }

        /* -- [DIR]24. P11 green background marks the last committed selection -- */
        /* Layer 1 (bottom): P11 green — last committed selection */
        if (bLastSel == ST_TRUE)
        {
            tRect.fX = 0.0f;
            tRect.fY = (float)iY;
            tRect.fW = (float)ptView->iWndWidth;
            tRect.fH = (float)ptView->iCellH;
            renderer_fill_rect(ptView->hRenderer, &tRect,
                               &g_dir_clrLastSel);
        }

        /* -- [DIR]25. P14 purple background marks multi-selected files -- */
        /* Layer 2 (middle): P14 purple — multi-selected files */
        if (iRow > 0)
        {
            dir_flat_entry_t *ptFE = &ptView->aptFlat[iRow - 1];
            if (!ptFE->ptNode->bIsDir
            &&  dir_is_multi_sel(ptView, ptFE->ptNode->szPath))
            {
                tRect.fX = 0.0f;
                tRect.fY = (float)iY;
                tRect.fW = (float)ptView->iWndWidth;
                tRect.fH = (float)ptView->iCellH;
                renderer_fill_rect(ptView->hRenderer, &tRect,
                                   &g_dir_clrMultiSel);
            }
        }

        /* -- [DIR]26. dir_render: blue background marks the keyboard cursor selection -- */
        /* Layer 3 (top): blue — keyboard/cursor selection */
        if (bSelected == ST_TRUE)
        {
            tRect.fX = 0.0f;
            tRect.fY = (float)iY;
            tRect.fW = (float)ptView->iWndWidth;
            tRect.fH = (float)ptView->iCellH;
            renderer_fill_rect(ptView->hRenderer, &tRect, &g_dir_clrSel);
        }

        tRect.fX = 4.0f;
        tRect.fY = (float)iY;
        tRect.fW = (float)(ptView->iWndWidth - 4);
        tRect.fH = (float)ptView->iCellH;

        /* -- [DIR]27. Rows are drawn as ".." / "[+/-] dir/" / file name -- */
        if (iRow == 0)
        {
            renderer_draw_text(ptView->hRenderer, "..", &tRect,
                               &g_dir_clrDD, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
        }
        else
        {
            iEntryIdx = iRow - 1;
            ptEntry   = &ptView->aptFlat[iEntryIdx];
            dir_build_prefix(ptEntry, szPrefix, sizeof(szPrefix));

            if (ptEntry->ptNode->bIsDir)
            {
                snprintf(szLine, sizeof(szLine), "%s[%c] %s/",
                         szPrefix,
                         ptEntry->ptNode->bExpanded ? '-' : '+',
                         ptEntry->ptNode->szName);
                renderer_draw_text(ptView->hRenderer, szLine, &tRect,
                                   &g_dir_clrDir, RENDERER_FONT_MONO,
                                   RENDERER_ALIGN_LEFT);
            }
            else
            {
                snprintf(szLine, sizeof(szLine), "%s%s",
                         szPrefix, ptEntry->ptNode->szName);
                renderer_draw_text(ptView->hRenderer, szLine, &tRect,
                                   &g_dir_clrFile, RENDERER_FONT_MONO,
                                   RENDERER_ALIGN_LEFT);
            }
        }
    }

    renderer_end_draw(ptView->hRenderer);
}

/* ==================================================================
 * Event handlers  (all run on the window thread)
 * ================================================================== */
/*
 * dir_handle_key() - Dispatch a keyboard event to the dir view.
 *
 * UP/DOWN move the cursor, PAGE_UP/PAGE_DOWN/HOME/END scroll, ENTER
 * activates the selection, SPACE selects a file (CTRL+SPACE toggles
 * multi-selection, P14/P60), LEFT/RIGHT collapse/expand a directory
 * (ALT+LEFT/RIGHT instead walk the P10 navigation history), ESCAPE
 * requests a non-blocking close (P9), F5 refreshes the tree (P22),
 * 'H'/'h' toggles hidden-file visibility (P21). A no-op if iCellH is
 * non-positive (renderer not yet created).
 *
 * Parameters:
 *   ptView  [IN/OUT] : view acted upon
 *   hWnd    [IN]     : window handle, forwarded to dir_navigate_to()/
 *                       dir_navigate_up()/gui_request_close()
 *   eKey    [IN]     : key that was pressed
 *   uiMods  [IN]     : modifier bitmask (GUI_MOD_CTRL/GUI_MOD_ALT)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_event_callback() - run on GUI_EVT_KEY_DOWN
 *
 */
static void dir_handle_key(dir_view_t  *ptView,
                             gui_window_t hWnd,
                             gui_key_t    eKey,
                             st_u8_t      uiMods)
{
    int       iVisRows   = dir_compute_visible_rows(ptView);
    st_bool_t bRedraw;

    LOG_TRACE("eKey=%d - uiMods=%d", eKey, uiMods);

    bRedraw    = ST_FALSE;

    switch (eKey)
    {
    case GUI_KEY_UP:
        /* -- [DIR]13. UP moves the cursor selection -- */
        if (ptView->iSelectedFlat > -1)
        {
            ptView->iSelectedFlat--;
            dir_scroll_to_sel(ptView);
            bRedraw = ST_TRUE;
        }
        /* -- [DIR]67. UP recovers from the dead iSelectedFlat == -2 -- */
        else if (ptView->iSelectedFlat == DIR_FLAT_NOT_SELECTED)
        {
            ptView->iSelectedFlat = -1; /* ".." */
            dir_scroll_to_sel(ptView);
            bRedraw = ST_TRUE;
        }
        break;

    case GUI_KEY_DOWN:
        /* -- [DIR]87. DOWN moves the cursor selection -- */
        if (ptView->iSelectedFlat < (ptView->iFlatCount - 1))
        {
            ptView->iSelectedFlat++;
            dir_scroll_to_sel(ptView);
            bRedraw = ST_TRUE;
        }
        /* -- [DIR]68. DOWN recovers from the dead iSelectedFlat == -2 -- */
        else if (ptView->iSelectedFlat == DIR_FLAT_NOT_SELECTED)
        {
            ptView->iSelectedFlat = -1; /* ".." */
            dir_scroll_to_sel(ptView);
            bRedraw = ST_TRUE;
        }
        break;

    case GUI_KEY_PAGE_UP:
        /* -- [DIR]69. PAGE_UP scrolls iScrollOffset up by one page -- */
        ptView->iScrollOffset -= iVisRows;
        if (ptView->iScrollOffset < 0) ptView->iScrollOffset = 0;
        bRedraw = ST_TRUE;
        break;

    case GUI_KEY_PAGE_DOWN:
        /* -- [DIR]70. PAGE_DOWN scrolls iScrollOffset down by one page -- */
        ptView->iScrollOffset += iVisRows;
        dir_scroll_clamp_min_max(ptView);
        bRedraw = ST_TRUE;
        break;

    case GUI_KEY_HOME:
        /* -- [DIR]71. HOME resets the scroll offset and selects the '..' row -- */
        ptView->iScrollOffset = 0;
        ptView->iSelectedFlat = -1;
        bRedraw = ST_TRUE;
        break;

    case GUI_KEY_END:
        /* -- [DIR]72. END scrolls to the last page and selects the last flat entry -- */
        ptView->iScrollOffset = dir_compute_max_scrollable_rows(ptView);
        ptView->iSelectedFlat = ptView->iFlatCount - 1;
        bRedraw = ST_TRUE;
        break;

    case GUI_KEY_ENTER:
        /* -- [DIR]14. ENTER activates the current selection (select/expand/collapse) -- */
        dir_activate_sel(ptView, hWnd, DIR_SELECT_TOGGLE);
        bRedraw = ST_TRUE;
        break;

    case GUI_KEY_SPACE:
        if (ptView->iSelectedFlat >= 0)
        {
            dir_node_t *ptNode;
            ptNode = ptView->aptFlat[ptView->iSelectedFlat].ptNode;
            if (uiMods & GUI_MOD_CTRL)
            {
                /* -- [DIR]16. CTRL+SPACE toggles multi-selection on files (P14/P60) -- */
                /* P14: CTRL+SPACE = toggle multi-selection (files only).
                 * P60: starting multi-sel clears single selection first. */
                if (!ptNode->bIsDir)
                {
                    if (ptView->szLastSelected[0] != '\0')
                    {
                        ptView->szLastSelected[0] = '\0';
                        if (ptView->bIsLineRunning)
                            line_set_selected("");
                    }
                    dir_toggle_multi_sel(ptView, ptNode->szPath);
                    bRedraw = ST_TRUE;
                    LOG_INFO("dir: multi-sel toggle '%s' (count=%d)",
                             ptNode->szPath, ptView->iMultiSelCount);
                }
            }
            else
            {
                /* -- [DIR]15. SPACE selects and clears multi-selection (P13/P60) -- */
                /* P13: SPACE = pure selection — update szSelected, no expand.
                 * P60: clear multi-selection before setting single select. */
                if (ptView->iMultiSelCount > 0)
                {
                    memset(ptView->aszMultiSel, 0,
                           sizeof(ptView->aszMultiSel));
                    ptView->iMultiSelCount = 0;
                    LOG_INFO("dir: multi-sel cleared on single SPACE");
                }

                /* -- [DIR]32. SPACE on a selected entry toggles deselection (P70) -- */
                /* P70: pressing SPACE again on the entry currently holding
                 * the single (green) selection clears it instead of
                 * re-committing the same path. */
                if (ptView->szLastSelected[0] != '\0'
                &&  strcmp(ptView->szLastSelected, ptNode->szPath) == 0)
                {
                    ptView->szLastSelected[0] = '\0';
                    if (ptView->bIsLineRunning)
                        line_set_selected("");
                    LOG_INFO("dir: deselected '%s' (SPACE toggle)",
                             ptNode->szPath);
                }
                else
                {
                    dir_commit_file_selection(ptView, ptNode);
                }
                /* BUG-08: refresh immediately so green highlight is visible */
                bRedraw = ST_TRUE;
            }
        }
        break;

    case GUI_KEY_LEFT:
        if (uiMods & GUI_MOD_ALT)
        {
            /* -- [DIR]18. ALT+LEFT navigate the history stack (P10) -- */
            /* P10: ALT+← = navigate history back */
            if (ptView->iNavHistHead > 0)
            {
                ptView->iNavHistHead--;
                dir_navigate_to(ptView,
                                ptView->aszNavHistory[ptView->iNavHistHead],
                                hWnd);
                bRedraw = ST_TRUE;
                LOG_INFO("dir: history back to '%s'",
                         ptView->aszNavHistory[ptView->iNavHistHead]);
            }
        }
        else
        {
            /* -- [DIR]17. LEFT collapse the selected directory (P12) -- */
            dir_activate_sel(ptView, hWnd, DIR_SELECT_COLLAPSE);
			bRedraw = ST_TRUE;
        }
        break;

    case GUI_KEY_RIGHT:
        if (uiMods & GUI_MOD_ALT)
        {
            /* -- [DIR]41. ALT+RIGHT navigate the history stack (P10) -- */
            if (ptView->iNavHistHead < ptView->iNavHistCount - 1)
            {
                ptView->iNavHistHead++;
                dir_navigate_to(ptView,
                                ptView->aszNavHistory[ptView->iNavHistHead],
                                hWnd);
                bRedraw = ST_TRUE;
                LOG_INFO("dir: history forward to '%s'",
                         ptView->aszNavHistory[ptView->iNavHistHead]);
            }
        }
        else
        {
            /* -- [DIR]78. RIGHT expand the selected directory (P12) -- */
            dir_activate_sel(ptView, hWnd, DIR_SELECT_EXPAND);
			bRedraw = ST_TRUE;
        }
        break;

    
    case GUI_KEY_ESCAPE:
        /* -- [DIR]19. ESCAPE requests a non-blocking window close (P9) -- */
        gui_request_close(hWnd);
        break;

    case GUI_KEY_F5:
        /* -- [DIR]20. F5 refreshes the tree preserving expansion (P22) -- */
        dir_refresh_tree(ptView);
        ptView->iFlatCount = 0;
        dir_flat_rebuild(ptView, ptView->ptRoot, -1, ST_FALSE, 0u);
        ptView->iScrollOffset = 0;
        if (ptView->iSelectedFlat >= ptView->iFlatCount)
        {
            ptView->iSelectedFlat = ptView->iFlatCount - 1;
        }
        bRedraw = ST_TRUE;
        LOG_INFO("dir: refreshed '%s' (%d entries)",
                 ptView->szRootPath, ptView->iFlatCount);
        break;

    default:
        /* -- [DIR]21. 'H'/'h' toggles hidden-file visibility (P21) -- */
        if (eKey >= GUI_KEY_PRINTABLE)
        {
            char cChar;
            cChar = (char)((int)eKey - (int)GUI_KEY_PRINTABLE);
            if (cChar == 'H' || cChar == 'h')
            {
                ptView->bShowHidden =
                    (ptView->bShowHidden == ST_TRUE)
                    ? ST_FALSE : ST_TRUE;

                /* P21/P22: reuse F5's expansion-preserving reload so
                 * toggling hidden files does not collapse open dirs */
                dir_refresh_tree(ptView);
                ptView->iFlatCount = 0;
                dir_flat_rebuild(ptView, ptView->ptRoot, -1, ST_FALSE, 0u);
                ptView->iScrollOffset = 0;
                if (ptView->iSelectedFlat >= ptView->iFlatCount)
                {
                    ptView->iSelectedFlat = ptView->iFlatCount - 1;
                }
                bRedraw = ST_TRUE;
                LOG_INFO("dir: hidden files %s",
                         ptView->bShowHidden ? "shown" : "hidden");
            }
        }
        break;
    }

    if (bRedraw == ST_TRUE)
    {
        gui_invalidate(hWnd);
    }
}

/*
 * dir_handle_click() - Dispatch a left-click to the dir view.
 *
 * Converts iY to a flat row index (iX unused - full-width rows), then
 * selects that row; a directory row also toggles expand/collapse. A
 * no-op if the click falls below the rendered content or iCellH is
 * non-positive (renderer not yet created).
 *
 * Parameters:
 *   ptView [IN/OUT] : view acted upon
 *   hWnd   [IN]     : window handle, forwarded to dir_activate_sel()/
 *                      gui_invalidate()
 *   iX     [IN]     : click X coordinate (unused, rows are full-width)
 *   iY     [IN]     : click Y coordinate, converted to a flat row index
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_event_callback() - run on GUI_EVT_MOUSE_DOWN (left button)
 *
 */
static void dir_handle_click(dir_view_t  *ptView,
                               gui_window_t hWnd,
                               int          iX,
                               int          iY)
{
    int               iClickRow;
    dir_flat_entry_t *ptEntry;

    LOG_TRACE("iX=%d - iY=%d", iX, iY);

    /* -- [DIR]73. Check for division by zero -- */
    if (ptView->iCellH == 0)
    {
        LOG_ERROR("iCellH is zero before use in division");
        return;
    }

    iClickRow = iY / ptView->iCellH + ptView->iScrollOffset;

    /* -- [DIR]22. left-click selects a row and expands directories -- */
    if (iClickRow == 0)
    {
        ptView->iSelectedFlat = -1;
    }
    else if (iClickRow <= ptView->iFlatCount)
    {
        ptView->iSelectedFlat = iClickRow - 1;
        ptEntry = &ptView->aptFlat[ptView->iSelectedFlat];
        if (ptEntry->ptNode->bIsDir)
        {
            dir_activate_sel(ptView, hWnd, DIR_SELECT_TOGGLE);
        }
    }
    else
    {
        return; /* click below content */
    }

    gui_invalidate(hWnd);
}

/*
 * dir_handle_scroll() - Dispatch a mouse-wheel event to the dir view.
 *
 * iDelta > 0 scrolls up (towards the beginning), < 0 scrolls down;
 * the resulting iScrollOffset is clamped in bounds. A no-op if iCellH
 * is non-positive (renderer not yet created).
 *
 * Parameters:
 *   ptView [IN/OUT] : view whose iScrollOffset is adjusted
 *   hWnd   [IN]     : window handle, forwarded to gui_invalidate()
 *   iDelta [IN]     : wheel delta (positive = up, negative = down)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - dir_event_callback() - run on GUI_EVT_SCROLL
 *
 */
static void dir_handle_scroll(dir_view_t  *ptView,
                                gui_window_t hWnd,
                                int          iDelta)
{
    LOG_TRACE("iDelta=%d", iDelta);

    /* -- [DIR]23. mouse wheel adjusts iScrollOffset within bounds -- */
    /* iDelta > 0 = scroll up (towards beginning), < 0 = scroll down */
    ptView->iScrollOffset -= iDelta;
    dir_scroll_clamp_min_max(ptView);
    gui_invalidate(hWnd);
}

/* ==================================================================
 * GUI event callback  (called from the window thread for all events)
 * ================================================================== */

/*
 * dir_event_callback() - GUI event dispatcher for the dir view.
 *
 * Registered as gui_window_desc_t.pfnEvent in dir_open() - invoked by
 * the window thread for every GUI event: GUI_EVT_PAINT creates the
 * renderer on first call then draws (dir_render()), GUI_EVT_RESIZE
 * updates the tracked size, GUI_EVT_KEY_DOWN/MOUSE_DOWN/SCROLL
 * dispatch to dir_handle_key()/dir_handle_click()/dir_handle_scroll(),
 * GUI_EVT_CLOSE releases the renderer. A no-op if ptEvent or pUserCtx
 * is NULL.
 *
 * Parameters:
 *   hWnd     [IN] : window handle the event occurred on
 *   ptEvent  [IN] : event descriptor (type + per-type union payload)
 *   pUserCtx [IN] : the dir_view_t* passed to gui_open_window()
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - not called directly by name: registered as gui_window_desc_t.
 *    pfnEvent in dir_open() and invoked by the window thread for
 *    every GUI event
 *
 */
static void dir_event_callback(gui_window_t  hWnd,
                                 gui_event_t  *ptEvent,
                                 void         *pUserCtx)
{
    dir_view_t *ptView;

    // No LOG_TRACE - R22: called by ay received event on the GUI view

    /* -- [DIR]75. a NULL ptEvent or pUserCtx is a silent no-op -- */
    if (ptEvent == NULL || pUserCtx == NULL) return;

    ptView = (dir_view_t *)pUserCtx;

    switch (ptEvent->eType)
    {
    case GUI_EVT_PAINT:
        /* -- [DIR]28. Dir GUI react on GUI_EVT_PAINT, first event creates renderer -- */
        /* Create renderer on first paint (HWND live at this point) */
        if (ptView->hRenderer == NULL)
        {
            if (renderer_create(hWnd, &ptView->hRenderer) == ST_NO_ERROR)
            {
                renderer_get_font_metrics(ptView->hRenderer,
                                          RENDERER_FONT_MONO,
                                          &ptView->iCellW,
                                          &ptView->iCellH);
                gui_get_size(hWnd,
                             &ptView->iWndWidth,
                             &ptView->iWndHeight);
            }
        }
        dir_render(ptView);
        break;

    case GUI_EVT_RESIZE:
        /* -- [DIR]29. Dir GUI react on GUI_EVT_RESIZE -- */
        gui_handle_resize_event(hWnd, ptEvent,
                                 &ptView->iWndWidth, &ptView->iWndHeight,
                                 ptView->hRenderer);
        break;

    case GUI_EVT_KEY_DOWN:
        /* -- [DIR]30. Dir GUI react on GUI_EVT_KEY_DOWN and dispatch -- */
        dir_handle_key(ptView, hWnd,
                       ptEvent->uData.tKey.eKey,
                       ptEvent->uData.tKey.uiMods);
        break;

    case GUI_EVT_MOUSE_DOWN:
        /* -- [DIR]33. Dir GUI react on GUI_EVT_MOUSE_DOWN and dispatch -- */
        if (ptEvent->uData.tMouse.eBtn == GUI_MOUSE_LEFT)
        {
            dir_handle_click(ptView, hWnd,
                             ptEvent->uData.tMouse.iX,
                             ptEvent->uData.tMouse.iY);
        }
        break;

    case GUI_EVT_SCROLL:
        /* -- [DIR]34. Dir GUI react on GUI_EVT_SCROLL and dispatch -- */
        dir_handle_scroll(ptView, hWnd, ptEvent->uData.tScroll.iDelta);
        break;

    case GUI_EVT_CLOSE:
        /* -- [DIR]76. Dir GUI react on GUI_EVT_CLOSE and release the renderer -- */
        if (ptView->hRenderer != NULL)
        {
            renderer_destroy(&ptView->hRenderer);
        }
        break;

    
    default:
        /* -- [DIR]77. any other/unhandled gui_event_t type is silently ignored -- */
        break;
    }
}

/* ==================================================================
 * Public API
 * ================================================================== */

st_u64_t dir_open(const char     *szPath,
                     st_bool_t      bIsLineRunning,
                     st_bool_t      bShowHidden,
                     dir_view_t   **pptView)
{
    dir_view_t    *ptView;
    gui_wnd_desc_t tDesc;
    st_error_t     eResult;
    char           szCwd[ST_MAX_PATH];
    char           szTitle[ST_MAX_PATH + 32];
    const char    *szRoot;

    LOG_TRACE("szPath=%p bIsLineRunning=%d bShowHidden=%d pptView=%p",
              (void *)szPath, (int)bIsLineRunning,
              (int)bShowHidden, (void *)pptView);

    /* -- [DIR]1. dir_open rejects NULL pptView -- */
    if (pptView == NULL)
    {
        LOG_ERROR("NULL parameter: pptView=%p", (void *)pptView);
        return ST_ERROR;
    }

    *pptView = NULL;

    /* -- [DIR]2. dir_open requires an initialized line context (bIsLineRunning) -- */
    if (!bIsLineRunning)
    {
        LOG_ERROR("Line context not initialized - call line_init() first");
        return ST_ERROR;
    }

    /* -- [DIR]3. dir_open resolves the root path to cwd when szPath is empty -- */
    /* Resolve root path */
    if (szPath == NULL || szPath[0] == '\0')
    {
        if (dir_getcwd(szCwd, sizeof(szCwd)) == NULL)
        {
            strncpy(szCwd, ".", sizeof(szCwd) - 1);
            szCwd[sizeof(szCwd) - 1] = '\0';
        }
        szRoot = szCwd;
    }
    else
    {
        szRoot = szPath;
    }

    /* -- [DIR]42. dir_open allocates & populates the GUI dir_view_t structure -- */
    /* Allocate view */
    ptView = (dir_view_t *)malloc(sizeof(dir_view_t));
    if (ptView == NULL)
    {
        LOG_ERROR("malloc failed for dir_view_t");
        return ST_ERROR;
    }
    memset(ptView, 0, sizeof(dir_view_t));

    /* -- [DIR]43. dir_open allocates & populates a flat list of entries -- */
    ptView->aptFlat = (dir_flat_entry_t *)mem_alloc(ST_DIR_FLAT_T, DIR_FLAT_MAX,
                                        &g_dir_ptCtx.uiAllocObjs[ST_DIR_FLAT_T]);
    if (ptView->aptFlat == NULL)
    {
        LOG_ERROR("malloc failed for aptFlat (%d entries)", DIR_FLAT_MAX);
        free(ptView);
        return ST_ERROR;
    }

    strncpy(ptView->szRootPath, szRoot, ST_MAX_PATH - 1);
    ptView->szRootPath[ST_MAX_PATH - 1] = '\0';
    ptView->bIsLineRunning= bIsLineRunning;
    ptView->bShowHidden   = bShowHidden;
    ptView->iSelectedFlat = -1;   /* ".." selected by default */
    ptView->iCellH        = 20;   /* overridden on first PAINT */
    ptView->iCellW        = 10;

    /* P10: seed navigation history with the initial root */
    strncpy(ptView->aszNavHistory[0], szRoot, ST_MAX_PATH - 1);
    ptView->aszNavHistory[0][ST_MAX_PATH - 1] = '\0';
    ptView->iNavHistHead  = 0;
    ptView->iNavHistCount = 1;

    /* -- [DIR]44. dir_open allocates and populates the root node -- */
    /* Create and populate root node */
    ptView->ptRoot = (dir_node_t*)mem_alloc(ST_DIR_NODE_T, 1,
                                           &g_dir_ptCtx.uiAllocObjs[ST_DIR_NODE_T]);   
    if (ptView->ptRoot == NULL)
    {
        free(ptView->aptFlat);
        free(ptView);
        return ST_ERROR;
    }

    strncpy(ptView->ptRoot->szPath, szRoot, ST_MAX_PATH - 1);
    strncpy(ptView->ptRoot->szName, szRoot, ST_MAX_PATH - 1);
    ptView->ptRoot->bIsDir    = ST_TRUE;
    ptView->ptRoot->bExpanded = ST_TRUE;
    ptView->ptRoot->iDepth    = -1;

    /* -- [DIR]4. dir_open loads the root's children honoring bShowHidden -- */
    eResult = dir_node_load_children(ptView->ptRoot, ptView->bShowHidden);
    if (eResult != ST_NO_ERROR)
    {
        dir_node_free_tree(ptView->ptRoot, ST_FALSE);
        free(ptView->aptFlat);
        free(ptView);
        return ST_ERROR;
    }

    ptView->iFlatCount = 0;
    dir_flat_rebuild(ptView, ptView->ptRoot, -1, ST_FALSE, 0u);

    /* -- [DIR]5. dir_open opens the GUI window and returns the populated view -- */
    /* Open window (blocks until HWND is live, per UC3.1 contract) */
    snprintf(szTitle, sizeof(szTitle), SZ_DIR_VIEW_TITLE, szRoot);
    memset(&tDesc, 0, sizeof(tDesc));
    tDesc.szTitle  = szTitle;
    tDesc.eType    = GUI_WND_DIR;
    tDesc.pfnEvent = dir_event_callback;
    tDesc.pUserCtx = ptView;

    eResult = gui_open_window(&tDesc, &ptView->hWnd);
    if (eResult != ST_NO_ERROR)
    {
        dir_node_free_tree(ptView->ptRoot, ST_FALSE);
        free(ptView->aptFlat);
        free(ptView);
        return ST_ERROR;
    }

    *pptView = ptView;
    g_dir_ptCtx.uiNbViewOpen = g_dir_ptCtx.uiNbViewOpen + 1;
    LOG_INFO("dir view opened: '%s' (%d flat entries)",
             szRoot, ptView->iFlatCount);
    return (st_u64_t)&g_dir_ptCtx;
}

st_u64_t dir_close(dir_view_t **pptView)
{
    dir_view_t *ptView;

    LOG_TRACE("pptView=%p", (void *)pptView);

    /* -- [DIR]6. dir_close rejects NULL pptView -- */
    if (pptView == NULL)
    {
        LOG_ERROR("pptView is NULL");
        return ST_ERROR;
    }

    ptView   = *pptView;
    *pptView = NULL;

    /* -- [DIR]7. dir_close is idempotent when *pptView is already NULL -- */
    if (ptView == NULL)
    {
        return (st_u64_t)&g_dir_ptCtx; /* idempotent */
    }

    /* -- [DIR]8. dir_close releases the window, tree and flat list -- */
    /* Close window: posts WM_CLOSE then joins the thread.
     * GUI_EVT_CLOSE callback (window thread) destroys the renderer
     * before the thread exits. */
    if (ptView->hWnd != NULL)
    {
        gui_close_window(ptView->hWnd);
        ptView->hWnd = NULL;
    }

    /* Renderer already destroyed in GUI_EVT_CLOSE callback */
    if (ptView->ptRoot != NULL)
    {
        dir_node_free_tree(ptView->ptRoot, ST_FALSE);
        ptView->ptRoot = NULL;
    }

    if (ptView->aptFlat != NULL)
    {
        free(ptView->aptFlat);
        ptView->aptFlat = NULL;
    }

    free(ptView);
    g_dir_ptCtx.uiNbViewOpen = g_dir_ptCtx.uiNbViewOpen - 1;
    LOG_INFO("dir view closed");
    return (st_u64_t)&g_dir_ptCtx;
}
