/*
 * line.c - ST4Ever console line reader and command dispatcher
 *
 * UC1:   fgets() loop, help/quit/trace stubs.
 * UC2:   Full trace on/off/toggle in line_cmd_trace().
 * UC4.2: Rich editor via console_set_raw() + console_read_key().
 *        line_read_rich(): cursor, deletion, CTRL shortcuts, ESC.
 * UC4.3: History UP/DOWN circular ring + ~/.st4ever_history.
 *        TAB completion: commands (1st word) and paths (rest).
 *        Ghost text: dim suffix shown at cursor.
 *        Contextual prompt: [T] and [selection] indicators.
 *        colors on/off: runtime ANSI toggle via c_*() functions.
 *        --script: batch mode via line_exec_script().
 *        Mutex-protected szSelected via line_set/get_selected().
 *        CTRL conflict resolution: TAB reserved for completion
 *        (CMD_IMAGE via "i"/"image" only); ENTER reserved for
 *        commit (CMD_MOUNT via "m"/"mount" only).
 * UC5:   where (cwd + selection), info (dashboard), history [N].
 *        P8:  line_update_console_title() — SetConsoleTitleA/OSC.
 *        P23bis: TAB inserts longest common prefix before cycling.
 *        P24: g_line_bColors = isatty(stdout) at line_init().
 *        trace clear (P27), trace level <lvl> (P28) sub-commands.
 * UC18.1: line_cmd_mount() / line_cmd_umount() + g_line_ptCtx.ptMountView.
 * UC19:   line_cmd_umount() interactive save dialog (P35).
 *         --st / --msa / --dir flags bypass dialog.
 * UC20:   line_cmd_image() — create .st/.msa from mounted content or dir.
 *         P41: ENTER in mount → selected file → edit_hex (mount.c).
 *         P37: 'F' in mount / --bootable flag → mount_make_bootable().
 */

#include "line.h"
#include "console.h"
#include "load.h"
#include "image_msa.h"
#include "file.h"
#include "trace.h"
#include "exec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>

#ifdef ST_PLATFORM_WINDOWS
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
    #include <io.h>       /* _isatty, _fileno */
    #include <direct.h>
    #include <dirent.h>
    #include <sys/stat.h>
    #define getcwd _getcwd
#else
    #include <unistd.h>
    #include <dirent.h>
    #include <sys/stat.h>
#endif

/* ------------------------------------------------------------------
 * The global line context structure
 * ------------------------------------------------------------------ */

static line_context_t  g_line_ptCtx = {.ulMagic = OBJ_MAGIC, 
                                       .eObject = ST_LINE_CTX,
                                       .iHistCount = -1};

/* ------------------------------------------------------------------
 * ANSI colour helpers — runtime-toggled via g_line_bColors
 * ------------------------------------------------------------------ */
/*
 * c_reset() - ANSI Escape Code : reset all colors, styles & attributes
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '0m'
 * 
 * This helper is currently called by:
 *  - line_cmd_help() - run on 'help' command 
 *  - line_cmd_where() - run on 'where' command 
 *  - line_cmd_info() - run on 'info' command 
 *  - line_cmd_history() - run on 'history' command
 *  - line_build_prompt() - run at each prompt rendering
 *  - line_redraw() - run at each line redrawing, e.g. ghost text
 *  - line_run() - run at start of the command line
 *  - line_print_warning() - run after the yellow warning message formatting
 *  - line_print_error() - run after the red error text formatting
 */
static inline const char *c_reset(void)
{
    // No LOG_TRACE - R22: used inline by callers

    /* -- [LINE]77. Use ANSI Escape Code for style resetting -- */
    return g_line_ptCtx.bColors ? "\033[0m"  : "";
}

/*
 * c_bold() - ANSI Escape Code : set text in bold
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '1m'
 * 
 * This helper is currently called by:
 *  - line_cmd_help() - run on 'history' command 
 *  - line_cmd_info() - run on 'info' command 
 *  - line_build_prompt() - run at each prompt rendering
 *  - line_run() - run at start of the command line
 */
static inline const char *c_bold(void)
{
    // No LOG_TRACE - R22: used inline by callers
    
    /* -- [LINE]78. Use ANSI Escape Code for bold text setting -- */
    return g_line_ptCtx.bColors ? "\033[1m"  : "";
}


/*
 * c_dim() - ANSI Escape Code : set text dim
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '2m'
 *
 * This helper is currently called by:
 *  - line_redraw() - run at each line redrawing, e.g. ghost text
 */
static inline const char *c_dim(void)
{
    // No LOG_TRACE - R22: used inline by callers
    
    /* -- [LINE]79. Use ANSI Escape Code for dim text setting -- */
    return g_line_ptCtx.bColors ? "\033[2m"  : "";
}

/*
 * c_green() - ANSI Escape Code : set text in green
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '92m'
 *
 * This helper is currently called by:
 *  - line_cmd_help() - run on 'help' command
 *  - line_cmd_where() - run on 'where' command
 *  - line_cmd_info() - run on 'info' command
 *  - line_build_prompt() - run at each prompt rendering
 */
static inline const char *c_green(void)
{
    // No LOG_TRACE - R22: used inline by callers
    
    /* -- [LINE]80. Use ANSI Escape Code for green text setting -- */
    return g_line_ptCtx.bColors ? "\033[92m" : "";
}

/*
 * c_yellow() - ANSI Escape Code : set text in yellow
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '93m'
 *
 * This helper is currently called by:
 *  - line_print_warning() - run after the yellow warning message formatting
 */
static inline const char *c_yellow(void)
{
    // No LOG_TRACE - R22: used inline by callers
    
    /* -- [LINE]81. Use ANSI Escape Code for yellow text setting -- */
    return g_line_ptCtx.bColors ? "\033[93m" : "";
}

/*
 * c_red() - ANSI Escape Code : set text in red
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '91m'
 *
 * This helper is currently called by:
 *  - line_print_error() - run after the red error text formatting
 */
static inline const char *c_red(void)
{
    // No LOG_TRACE - R22: used inline by callers
    
    /* -- [LINE]82. Use ANSI Escape Code for red text setting -- */
    return g_line_ptCtx.bColors ? "\033[91m" : "";
}

/*
 * c_cyan() - ANSI Escape Code : set text in cyan
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '96m'
 *
 * This helper is currently called by:
 *  - line_cmd_help() - run on 'help' command
 *  - line_cmd_where() - run on 'where' command
 *  - line_cmd_info() - run on 'info' command
 *  - line_run() - run at start of the command line
 */
static inline const char *c_cyan(void)
{
    // No LOG_TRACE - R22: used inline by callers
    
    /* -- [LINE]83. Use ANSI Escape Code for cyan text setting -- */
    return g_line_ptCtx.bColors ? "\033[96m" : "";
}

/*
 * c_gray() - ANSI Escape Code : set text in gray
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   char* - the ANSI Escape Code '90m'
 *
 * This helper is currently called by:
 *  - line_cmd_help() - run on 'help' command
 *  - line_cmd_where() - run on 'where' command
 *  - line_cmd_info() - run on 'info' command
 *  - line_cmd_history() - run on 'history' command
 *  - line_build_prompt() - run at each prompt rendering
 */
static inline const char *c_gray(void)
{
    // No LOG_TRACE - R22: used inline by callers
    
    /* -- [LINE]84. Use ANSI Escape Code for gray text setting -- */
    return g_line_ptCtx.bColors ? "\033[90m" : "";
}

/* ------------------------------------------------------------------
 * Text Utilities
 * ------------------------------------------------------------------ */
/*
 * line_path_basename() - Extract the file name from a complete path
 *
 * NOTE: This algorithm is developed from scratch for portability between
 *       Win32/Linux : basename() is not portable.
 *       Code does not use existing strrchr() to test both '\' and '/' in
 *       a single test.
 *
 * Parameters:
 *   szPath [IN] : the path from which the file name is extracted
 *
 * Returns:
 *   char* - the 'basename' from path
 *
 * This helper is currently called by:
 *  - line_update_console_title() - run when console window's title is refreshed
 *  - line_cmd_info() - run on 'info' command
 *  - line_build_prompt() - run at each prompt rendering (selected file)
 */
static const char *line_path_basename(const char *szPath)
{
    const char *p;
    const char *pLast;

    // No LOG_TRACE - R22: used inlined by parent callers
    
    /* -- [LINE]87. Log an error in case of NULL parameter or empty string -- */
    if (szPath == NULL || szPath[0] == '\0')
    {
        LOG_ERROR("NULL parameter or empty string");
        return szPath;
    }

    /* -- [LINE]88. Keep last part of the path (after last '\' or '/') -- */
    pLast = szPath;
    for (p = szPath; *p != '\0'; p++)
    {
        if (*p == '/' || *p == '\\')
        {
            pLast = p + 1;
        }
    }
    return pLast;
}

/*
 * line_truncate_path_for_title() - Shorten a path so it fits in a fixed
 * title buffer, keeping its tail (most discriminating part) visible.
 *
 * NOTE: truncates from the LEFT ("...\<tail>") rather than the right -
 * the deepest directory/file name is more useful than the common prefix
 * when the string is squeezed into a console/window title bar.
 *
 * Parameters:
 *   szPath   [IN]  : path to shorten (may be longer than uiMaxLen)
 *   szOut    [OUT] : buffer receiving the shortened, NUL-terminated path
 *   uiMaxLen [IN]  : size of szOut in bytes, including the NUL terminator
 *
 * Returns:
 *   ST_NO_ERROR
 *   ST_ERROR - NULL parameter
 *
 * This helper is currently called by:
 *  - line_update_console_title() - shortens szCwd before it is
 *    formatted into the fixed-size console title buffer
 */
static st_error_t line_truncate_path_for_title(const char *szPath,
                                                char       *szOut,
                                                size_t      uiMaxLen)
{
    static const char szEllipsis[] = "...";
    size_t             uiLen;
    size_t             uiTailLen;

    // No LOG_TRACE - R22: used inline by parent callers
    
    /* -- [LINE]93. Log an error on NULL parameter or null length -- */
    if (szPath == NULL || szOut == NULL || uiMaxLen == 0)
    {
        LOG_ERROR("NULL parameter: szPath=%p szOut=%p",
                        (void *)szPath, (void *)szOut);
        return ST_ERROR;
    }

    uiLen = strlen(szPath);

    /* -- [LINE]89. Keep shorter text unchanged -- */
    if (uiLen < uiMaxLen)
    {
        strcpy(szOut, szPath);
        return ST_NO_ERROR;
    }

    /* -- [LINE]90. Suppress ellipsis when output string is requested too short  -- */
    if (uiMaxLen <= sizeof(szEllipsis))
    {
        strncpy(szOut, szPath + uiLen - (uiMaxLen - 1), uiMaxLen - 1);
        szOut[uiMaxLen - 1] = '\0';
        return ST_NO_ERROR;
    }

    /* -- [LINE]91. Keep the tail of the path, prefixed with "..." -- */
    uiTailLen = uiMaxLen - 1 - (sizeof(szEllipsis) - 1);
    strcpy(szOut, szEllipsis);
    strcpy(szOut + (sizeof(szEllipsis) - 1), szPath + uiLen - uiTailLen);

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Console title update (P8)
 * ------------------------------------------------------------------ */

st_error_t line_update_console_title()
{
    char        szTitle[256];
    char        szSel[ST_MAX_PATH];
    char        szCwdShort[128];
    char        szSelShort[64];
    const char *pBase;

    LOG_TRACE("Time to update console title...");

    /* -- [LINE]85. Return an error if called line is not running -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    line_truncate_path_for_title(g_line_ptCtx.szCwd, szCwdShort,
                    sizeof(szCwdShort));
    szSel[0]  = '\0';

    line_get_selected(szSel, sizeof(szSel));

    if (szSel[0] != '\0')
    {
        /* -- [LINE]86. Console title is APP VERSION | cwd | [[sel:basename][T]] -- */
        pBase = line_path_basename(szSel);
        line_truncate_path_for_title(pBase ? pBase : szSel, szSelShort,
                        sizeof(szSelShort));
        snprintf(szTitle, sizeof(szTitle),
                        "%s %s | %s | sel: %s%s",
                        ST_APP_NAME, ST_APP_VERSION, szCwdShort,
                        szSelShort,
                        trace_is_open() ? " | [T]" : "");
    }
    else
    {
        /* -- [LINE]92. Console title is APP VERSION | cwd | [[T]] -- */
        snprintf(szTitle, sizeof(szTitle),
                        "%s %s | %s%s",
                        ST_APP_NAME, ST_APP_VERSION, szCwdShort,
                        trace_is_open() ? " | [T]" : "");
    }

#ifdef ST_PLATFORM_WINDOWS
    SetConsoleTitleA(szTitle);
#else
    printf("\033]0;%s\007", szTitle);
    fflush(stdout);
#endif

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Module-level state
 * ------------------------------------------------------------------ */
static char g_line_aDirNavHist[DIR_NAV_HIST_MAX][ST_MAX_PATH];
static int  g_line_iDirNavHistHead  = -1;
static int  g_line_iDirNavHistCount = 0;

/* ------------------------------------------------------------------
 * History ring buffer
 * ------------------------------------------------------------------ */
/* Map virtual index (0=oldest, count-1=newest) to physical slot. */
static int line_hist_phys(int iVirt)
{
    return (g_line_ptCtx.iHistHead - g_line_ptCtx.iHistCount + iVirt
            + LINE_HISTORY_MAX) % LINE_HISTORY_MAX;
}

/* ------------------------------------------------------------------
 * Command table
 * ------------------------------------------------------------------ */

typedef struct cmd_entry_s
{
    const char *szFull;
    const char *szShort;
    cmd_id_t    eId;
    const char *szSynopsis;
    const char *szHelp;
} cmd_entry_t;

static const cmd_entry_t g_line_aCmds[] =
{
    { "help",    "h", CMD_HELP,
      "help",
      "Show this help message" },

    { "quit",    "q", CMD_QUIT,
      "quit",
      "Close all views and exit ST4Ever" },

    { "dir",     "d", CMD_DIR,
      "dir [-a] [--select <path>] [--unselect] [path]",
      "Open a directory tree view (defaults to cwd)" },

    { "load",    "l", CMD_LOAD,
      "load [file]",
      "Load a file into emulated ST memory" },

    { "edit",    "e", CMD_EDIT,
      "edit [file]",
      "Open a file in the text or hex editor" },

    { "image",   "i", CMD_IMAGE,
      "image [path]",
      "Create a .st/.msa disk image from a directory" },

    { "mount",   "m", CMD_MOUNT,
      "mount [path]",
      "Mount a directory or .st/.msa image on A:\\" },

    { "where",   "w", CMD_WHERE,
      "where",
      "Show current working directory and selected file" },

    { "trace",   "t", CMD_TRACE,
      "trace [on|off]",
      "Toggle / open / close the trace console" },

    { "execute", "x", CMD_EXECUTE,
      "execute [file]",
      "Execute an Atari ST binary (.PRG .TTP .TOS)" },

    { "colors",  "c", CMD_COLORS,
      "colors [on|off]",
      "Enable or disable ANSI colour output" },

    { "info",    "n", CMD_INFO,
      "info",
      "Show application status dashboard" },

    { "history", "y", CMD_HISTORY,
      "history [N]",
      "Show last N history entries (default 10)" },

    { "st2msa",  "s", CMD_ST2MSA,
      "st2msa [--dir path] [--all] [-r]",
      "Convert .st disk image(s) to .msa format" },

    { "msa2st",  "a", CMD_MSA2ST,
      "msa2st [--dir path] [--all] [-r]",
      "Convert .msa disk image(s) to .st format" },

    { "script",  "r", CMD_SCRIPT,
      "script <file>",
      "Run commands from a script file" },
};

/* ------------------------------------------------------------------
 * Internal: string helpers
 * ------------------------------------------------------------------ */

/*
 * line_trim() - Strip leading and trailing whitespace from a string,
 * in place.
 *
 * Parameters:
 *   szStr [IN/OUT] : string to trim (untouched if NULL)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 *  - line_parse_cmd() - trims the raw command buffer before tokenizing
 */
static void line_trim(char *szStr)
{
    char  *pStart;
    char  *pEnd;
    size_t uiLen;

    // No LOG_TRACE - R22: used inline by parent callers

    /* -- [LINE]94. Do nothing on a NULL string -- */
    if (szStr == NULL)
    {
        return;
    }

    /* -- [LINE]95. Skip leading whitespace -- */
    pStart = szStr;
    while (*pStart != '\0' && isspace((unsigned char)*pStart))
    {
        pStart++;
    }

    /* -- [LINE]96. All-whitespace input: result is an empty string -- */
    uiLen = strlen(pStart);
    if (uiLen == 0)
    {
        szStr[0] = '\0';
        return;
    }

    /* -- [LINE]97. Cut trailing whitespace -- */
    pEnd = pStart + uiLen - 1;
    while (pEnd > pStart && isspace((unsigned char)*pEnd))
    {
        pEnd--;
    }
    *(pEnd + 1) = '\0';

    /* -- [LINE]98. Shift the trimmed text to the buffer start -- */
    if (pStart != szStr)
    {
        memmove(szStr, pStart, (size_t)(pEnd - pStart + 2));
    }
}


/* ------------------------------------------------------------------
 * Internal: command tokenizer (backslash-escape aware)
 * ------------------------------------------------------------------ */

/*
 * line_next_token_unescape() - Split *ppPtr in place on unescaped
 * whitespace and return the next token.
 *
 * NOTE: recognized escape sequences (\<space>, \(, \)) are collapsed -
 * the backslash is removed and the next char is kept literally. Other
 * backslash combos are left as-is (BUG-03: lets a filename containing a
 * space round-trip through TAB completion and the command line).
 *
 * Parameters:
 *   ppPtr [IN/OUT] : must initially point to the start of the buffer;
 *                    each call advances it past the found token (and
 *                    its terminating NUL/space)
 *
 * Returns:
 *   char* - the start of the next token, or NULL when none remain
 *
 * This helper is currently called by:
 *  - line_parse_cmd() - splits the trimmed command line into argv[]
 */
static char *line_next_token_unescape(char **ppPtr)
{
    char *pRead;
    char *pWrite;
    char *pStart;
    char  cNext;

    // No LOG_TRACE - R22: used inline by parent callers

    pRead = *ppPtr;

    /* -- [LINE]99. Skip leading whitespace -- */
    while (*pRead == ' ' || *pRead == '\t')
        pRead++;

    /* -- [LINE]100. End of buffer: no more tokens -- */
    if (*pRead == '\0')
    {
        *ppPtr = pRead;
        return NULL;
    }

    pStart = pRead;
    pWrite = pRead;

    while (*pRead != '\0')
    {
        /* -- [LINE]101. Escaped space/tab/paren: copy the char literally -- */
        if (*pRead == '\\')
        {
            cNext = *(pRead + 1);
            if (cNext == ' ' || cNext == '\t' ||
                cNext == '(' || cNext == ')')
            {
                pRead++;
                *pWrite++ = *pRead++;
                continue;
            }
        }
        /* -- [LINE]102. Unescaped whitespace ends the token -- */
        if (*pRead == ' ' || *pRead == '\t')
        {
            *pWrite = '\0';
            pRead++;
            break;
        }
        *pWrite++ = *pRead++;
    }

    /* -- [LINE]103. Token ran to end of buffer: terminate it here -- */
    if (*pRead == '\0')
        *pWrite = '\0';

    *ppPtr = pRead;
    return pStart;
}

/* ------------------------------------------------------------------
 * Internal: command parser
 * ------------------------------------------------------------------ */

/*
 * line_parse_cmd() - Trim, tokenize and identify a raw command line.
 *
 * Parameters:
 *   szInput  [IN]  : raw command line (unmodified; copied internally)
 *   ptParsed [OUT] : filled with szRaw, argv[]/argc and the resolved
 *                    eCmd (CMD_NONE on blank input, CMD_UNKNOWN if
 *                    argv[0] matches no entry in g_line_aCmds[])
 *
 * Returns:
 *   ST_NO_ERROR
 *   ST_ERROR - NULL parameter
 *
 * This helper is currently called by:
 *  - line_exec_script_line() - one line of a script/--script file
 *  - line_run() - one line typed interactively
 */
static st_error_t line_parse_cmd(const char   *szInput,
                                  parsed_cmd_t *ptParsed)
{
    char      *pToken;
    char      *pSaveptr;
    int        iArgIdx;
    size_t     uiCmdCount;
    size_t     uiIdx;
    st_bool_t  bFound;

    LOG_TRACE("szInput='%s'", szInput);

    /* -- [LINE]104. Reject NULL input or NULL output struct -- */
    if (szInput == NULL || ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter: szInput=%p ptParsed=%p",
                  (void *)szInput, (void *)ptParsed);
        return ST_ERROR;
    }

    /* -- [LINE]105. Reset the output struct and default to CMD_UNKNOWN -- */
    memset(ptParsed, 0, sizeof(parsed_cmd_t));
    ptParsed->eCmd = CMD_UNKNOWN;

    /* -- [LINE]106. Copy the raw line, then a trimmed working copy -- */
    strncpy(ptParsed->szRaw, szInput, ST_MAX_CMD - 1);
    ptParsed->szRaw[ST_MAX_CMD - 1] = '\0';

    strncpy(ptParsed->szArgBuf, szInput, ST_MAX_CMD - 1);
    ptParsed->szArgBuf[ST_MAX_CMD - 1] = '\0';
    line_trim(ptParsed->szArgBuf);

    /* -- [LINE]107. Blank line (after trim): CMD_NONE, no tokens -- */
    if (ptParsed->szArgBuf[0] == '\0')
    {
        ptParsed->eCmd = CMD_NONE;
        return ST_NO_ERROR;
    }

    /* -- [LINE]108. Tokenize the trimmed line into argv[]/argc -- */
    iArgIdx  = 0;
    pSaveptr = ptParsed->szArgBuf;

    while (iArgIdx < LINE_MAX_ARGS)
    {
        pToken = line_next_token_unescape(&pSaveptr);
        if (pToken == NULL)
            break;
        ptParsed->aszArgv[iArgIdx] = pToken;
        iArgIdx++;
    }
    ptParsed->iArgc = iArgIdx;

    /* -- [LINE]109. No token produced: CMD_NONE -- */
    if (iArgIdx == 0)
    {
        ptParsed->eCmd = CMD_NONE;
        return ST_NO_ERROR;
    }

    /* -- [LINE]110. Match argv[0] against the full/short command table -- */
    uiCmdCount = ST_ARRAY_SIZE(g_line_aCmds);
    bFound     = ST_FALSE;

    for (uiIdx = 0; uiIdx < uiCmdCount; uiIdx++)
    {
        const cmd_entry_t *ptEntry;
        ptEntry = &g_line_aCmds[uiIdx];

        if (strcmp(ptParsed->aszArgv[0], ptEntry->szFull)  == 0
        ||  strcmp(ptParsed->aszArgv[0], ptEntry->szShort) == 0)
        {
            ptParsed->eCmd = ptEntry->eId;
            bFound = ST_TRUE;
            break;
        }
    }

    /* -- [LINE]111. No match: leave eCmd as CMD_UNKNOWN -- */
    if (bFound == ST_FALSE)
    {
        ptParsed->eCmd = CMD_UNKNOWN;
    }

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * History file path
 * ------------------------------------------------------------------ */

static st_error_t line_history_default_path(char *szOut, size_t uiMax)
{
    const char *szHome;

#ifdef ST_PLATFORM_WINDOWS
    szHome = getenv("HOME");           /* MSYS2 sets this    */
    if (szHome == NULL)
        szHome = getenv("USERPROFILE"); /* cmd.exe fallback  */
#else
    szHome = getenv("HOME");
#endif

    if (szHome == NULL || szHome[0] == '\0')
    {
        LOG_INFO("HOME not set - history file disabled");
        return ST_ERROR;
    }

    snprintf(szOut, uiMax, "%s/.st4ever_history", szHome);
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public history API
 * ------------------------------------------------------------------ */

static st_error_t line_history_add(const char *szCmd)
{
    int    iLastPhys;
    size_t uiCmdLen;

    /* -- [LINE]25. Reject a NULL command string -- */
    if (szCmd == NULL)
    {
        return ST_ERROR;
    }

    /* -- [LINE]26. Empty command string is silently ignored -- */
    uiCmdLen = strlen(szCmd);
    if (uiCmdLen == 0)
    {
        return ST_NO_ERROR;
    }

    /* -- [LINE]27. Duplicate of the most recent entry is ignored -- */
    if (g_line_ptCtx.iHistCount > 0)
    {
        iLastPhys = line_hist_phys(g_line_ptCtx.iHistCount - 1);
        if (strcmp(g_line_ptCtx.aHistory[iLastPhys], szCmd) == 0)
        {
            return ST_NO_ERROR;
        }
    }

    /* -- [LINE]28. Store entry, advance ring head, cap count at LINE_HISTORY_MAX -- */
    strncpy(g_line_ptCtx.aHistory[g_line_ptCtx.iHistHead], szCmd, ST_MAX_CMD - 1);
    g_line_ptCtx.aHistory[g_line_ptCtx.iHistHead][ST_MAX_CMD - 1] = '\0';

    g_line_ptCtx.iHistHead = (g_line_ptCtx.iHistHead + 1) % LINE_HISTORY_MAX;
    if (g_line_ptCtx.iHistCount < LINE_HISTORY_MAX)
    {
        g_line_ptCtx.iHistCount++;
    }

    return ST_NO_ERROR;
}

static int line_history_count(void)
{
    return g_line_ptCtx.iHistCount;
}

static st_error_t line_history_get(int iVirtIdx, char *szBuf, size_t uiLen)
{
    int iPhys;

    /* -- [LINE]29. Reject a NULL/zero-length output buffer -- */
    if (szBuf == NULL || uiLen == 0)
    {
        return ST_ERROR;
    }
    /* -- [LINE]30. Reject a virtual index outside [0, count) -- */
    if (iVirtIdx < 0 || iVirtIdx >= g_line_ptCtx.iHistCount)
    {
        return ST_ERROR;
    }

    /* -- [LINE]31. Translate virtual index to physical ring slot and copy -- */
    iPhys = line_hist_phys(iVirtIdx);
    strncpy(szBuf, g_line_ptCtx.aHistory[iPhys], uiLen - 1);
    szBuf[uiLen - 1] = '\0';

    return ST_NO_ERROR;
}

static st_error_t line_history_save(const char *szPath)
{
    char   szDefaultPath[ST_MAX_PATH];
    FILE  *pFile;
    int    iVirt;
    int    iPhys;

    if (szPath == NULL)
    {
        if (line_history_default_path(szDefaultPath,
                                       sizeof(szDefaultPath)) != ST_NO_ERROR)
        {
            return ST_ERROR;
        }
        szPath = szDefaultPath;
    }

    pFile = fopen(szPath, "w");
    if (pFile == NULL)
    {
        LOG_INFO("history_save: cannot open '%s': %s",
                 szPath, strerror(errno));
        return ST_ERROR;
    }

    /* -- [LINE]33. Write every entry to file in virtual (oldest-first) order -- */
    for (iVirt = 0; iVirt < g_line_ptCtx.iHistCount; iVirt++)
    {
        iPhys = line_hist_phys(iVirt);
        fprintf(pFile, "%s\n", g_line_ptCtx.aHistory[iPhys]);
    }

    fclose(pFile);
    LOG_INFO("history saved to '%s' (%d entries)",
             szPath, g_line_ptCtx.iHistCount);
    return ST_NO_ERROR;
}

static st_error_t line_history_load(const char *szPath)
{
    char   szDefaultPath[ST_MAX_PATH];
    char   szLine[ST_MAX_CMD];
    FILE  *pFile;
    size_t uiLen;

    g_line_ptCtx.iHistCount = 0;
    
    if (szPath == NULL)
    {
        if (line_history_default_path(szDefaultPath,
                                       sizeof(szDefaultPath)) != ST_NO_ERROR)
        {
            return ST_NO_ERROR; /* no HOME — not an error */
        }
        szPath = szDefaultPath;
    }

    /* -- [LINE]35. Missing file is acceptable (first run), not an error -- */
    pFile = fopen(szPath, "r");
    if (pFile == NULL)
    {
        /* File not found is acceptable (first run) */
        return ST_NO_ERROR;
    }

    /* -- [LINE]34. Read lines, skip blank/comment ones, feed the rest to history_add -- */
    while (fgets(szLine, sizeof(szLine), pFile) != NULL)
    {
        /* Strip trailing CR/LF */
        uiLen = strlen(szLine);
        while (uiLen > 0 &&
               (szLine[uiLen - 1] == '\n' || szLine[uiLen - 1] == '\r'))
        {
            szLine[--uiLen] = '\0';
        }

        if (uiLen > 0 && szLine[0] != '#')
        {
            line_history_add(szLine);
        }
    }

    fclose(pFile);
    LOG_INFO("history loaded from '%s' (%d entries)",
             szPath, g_line_ptCtx.iHistCount);
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public completion query API
 * ------------------------------------------------------------------ */

static int line_complete_cmd_query(const char *szPrefix,
                             char       (*aOut)[ST_MAX_PATH],
                             int         iMaxOut)
{
    size_t uiCmdCount;
    size_t uiIdx;
    size_t uiPrefixLen;
    int    iCount;

    /* -- [LINE]36. Reject NULL prefix/output array or a non-positive max -- */
    if (szPrefix == NULL || aOut == NULL || iMaxOut <= 0)
    {
        return -1;
    }

    uiCmdCount  = ST_ARRAY_SIZE(g_line_aCmds);
    uiPrefixLen = strlen(szPrefix);
    iCount      = 0;

    /* -- [LINE]37. Scan the command table, match on full name or shortcut -- */
    for (uiIdx = 0; uiIdx < uiCmdCount && iCount < iMaxOut; uiIdx++)
    {
        const cmd_entry_t *ptE = &g_line_aCmds[uiIdx];

        /* Match on full name or single-letter shortcut */
        if (strncmp(ptE->szFull,  szPrefix, uiPrefixLen) == 0
        ||  strncmp(ptE->szShort, szPrefix, uiPrefixLen) == 0)
        {
            /* Always store the full name as the candidate */
            strncpy(aOut[iCount], ptE->szFull, ST_MAX_PATH - 1);
            aOut[iCount][ST_MAX_PATH - 1] = '\0';
            iCount++;
        }
    }

    return iCount;
}

/* line_split_path() - split a partial path into dir and name prefix.
 * If no separator, szDir = "." and szName = szPath.
 * This helper is currently called by:
 * - line_complete_path_query() ([LINE]42) - tested indirectly whenever
 *   path completion is exercised (both branches: with and without a
 *   directory separator in the typed prefix). */
static void line_split_path(const char *szPath,
                              char       *szDir,  size_t uiDirMax,
                              char       *szName, size_t uiNameMax)
{
    /* -- [LINE]38. Split "dir/name" prefix; no separator falls back to dir="." -- */
    const char *p;
    const char *pLastSep;
    size_t      uiDirLen;

    pLastSep = NULL;
    for (p = szPath; *p != '\0'; p++)
    {
        if (*p == '/' || *p == '\\')
        {
            pLastSep = p;
        }
    }

    if (pLastSep == NULL)
    {
        strncpy(szDir, ".", uiDirMax - 1);
        szDir[uiDirMax - 1] = '\0';
        strncpy(szName, szPath, uiNameMax - 1);
        szName[uiNameMax - 1] = '\0';
    }
    else
    {
        uiDirLen = (size_t)(pLastSep - szPath + 1); /* include sep */
        if (uiDirLen >= uiDirMax)
        {
            uiDirLen = uiDirMax - 1;
        }
        memcpy(szDir, szPath, uiDirLen);
        szDir[uiDirLen] = '\0';

        strncpy(szName, pLastSep + 1, uiNameMax - 1);
        szName[uiNameMax - 1] = '\0';
    }
}

/* Unescape a path token: "foo\ bar" → "foo bar", "foo\(bar\)" → "foo(bar)".
 * Recognised sequences: \<space>, \(, \).  Other backslash combos pass through
 * unchanged (e.g. directory separators on Windows are left untouched).
 * This helper is currently called by:
 * - line_complete_path_query() ([LINE]42) - tested indirectly via the
 *   BUG-03 regression fixture (a real file with a space in its name). */
static void line_unescape_path(const char *szSrc,
                                char       *szDst,
                                size_t      uiDst)
{
    /* -- [LINE]39. Recognise \<space>/\(/\); other backslashes pass through -- */
    size_t      uiOut = 0;
    const char *p     = szSrc;
    char        c;

    while (*p != '\0' && uiOut + 1 < uiDst)
    {
        if (*p == '\\' && *(p + 1) != '\0')
        {
            c = *(p + 1);
            if (c == ' ' || c == '(' || c == ')')
            {
                p++;
                szDst[uiOut++] = *p++;
                continue;
            }
        }
        szDst[uiOut++] = *p++;
    }
    szDst[uiOut] = '\0';
}

/* Escape a path candidate for shell-style insertion into the command buffer.
 * Characters escaped: space, (, ).
 * This helper is currently called by:
 * - line_complete_path_query() ([LINE]42) - tested indirectly via the
 *   BUG-03 regression fixture (a real file with a space in its name). */
static void line_escape_path(const char *szSrc,
                               char       *szDst,
                               size_t      uiDst)
{
    /* -- [LINE]40. Escape space, '(' and ')' with a leading backslash -- */
    size_t      uiOut = 0;
    const char *p     = szSrc;

    while (*p != '\0' && uiOut + 2 < uiDst)
    {
        if (*p == ' ' || *p == '(' || *p == ')')
        {
            szDst[uiOut++] = '\\';
        }
        szDst[uiOut++] = *p++;
    }
    szDst[uiOut] = '\0';
}

static int line_complete_path_query(const char *szPrefix,
                              const char *szCwd,
                              char       (*aOut)[ST_MAX_PATH],
                              int         iMaxOut)
{
    char           szDir[ST_MAX_PATH];
    char           szNamePfx[ST_MAX_PATH];
    char           szUnescapedPfx[ST_MAX_PATH];
    char           szEscaped[ST_MAX_PATH];
    char           szScanDir[ST_MAX_PATH];
    char           szFullPath[ST_MAX_PATH + ST_MAX_PATH];
    DIR           *pDir;
    struct dirent *pEntry;
    struct stat    tStat;
    size_t         uiPrefixLen;
    int            iCount;
    int            bIsDir;

    ST_UNUSED(szCwd);

    /* -- [LINE]41. Reject NULL prefix/output array or a non-positive max -- */
    if (szPrefix == NULL || aOut == NULL || iMaxOut <= 0)
    {
        return -1;
    }

    /* -- [LINE]42. Unescape prefix, split dir/name, open the scan directory -- */
    /* Unescape the incoming prefix so filesystem comparisons work with
     * actual filenames (e.g. "My\ File" → "My File"). */
    line_unescape_path(szPrefix, szUnescapedPfx, sizeof(szUnescapedPfx));

    line_split_path(szUnescapedPfx, szDir, sizeof(szDir),
                    szNamePfx, sizeof(szNamePfx));

    /* Use szDir directly for scanning (may be "." for relative) */
    strncpy(szScanDir, szDir, sizeof(szScanDir) - 1);
    szScanDir[sizeof(szScanDir) - 1] = '\0';

    /* -- [LINE]43. Non-existent scan directory yields 0 candidates, no crash -- */
    pDir = opendir(szScanDir);
    if (pDir == NULL)
    {
        return 0;
    }

    uiPrefixLen = strlen(szNamePfx);
    iCount      = 0;

    /* -- [LINE]44. Filter entries by name prefix, skip ./.., mark dirs with trailing '/' -- */
    while ((pEntry = readdir(pDir)) != NULL && iCount < iMaxOut)
    {
        if (strcmp(pEntry->d_name, ".") == 0 ||
            strcmp(pEntry->d_name, "..") == 0)
        {
            continue;
        }

        if (uiPrefixLen > 0 &&
            strncmp(pEntry->d_name, szNamePfx, uiPrefixLen) != 0)
        {
            continue;
        }

        /* Build full path for stat() */
        snprintf(szFullPath, sizeof(szFullPath),
                 "%s%s", szScanDir, pEntry->d_name);

        bIsDir = 0;
        if (stat(szFullPath, &tStat) == 0 && S_ISDIR(tStat.st_mode))
        {
            bIsDir = 1;
        }

        /* Build candidate: escape special chars (spaces, parens) so the
         * result can be inserted directly into the command buffer.
         * The dir part is already from the user-typed prefix (escaped or
         * plain), so it is kept as-is; only the filename part is escaped. */
        {
            const char *szDirPfx;
            size_t      uiDirLen;
            size_t      uiNameLen;
            size_t      uiPos;

            szDirPfx = (strcmp(szDir, ".") == 0) ? "" : szDir;
            uiDirLen  = strlen(szDirPfx);

            /* Escape the filename component */
            line_escape_path(pEntry->d_name, szEscaped, sizeof(szEscaped));
            uiNameLen = strlen(szEscaped);

            if (uiDirLen + uiNameLen + 2 >= ST_MAX_PATH)
            {
                continue;
            }
            uiPos = 0;
            memcpy(aOut[iCount], szDirPfx, uiDirLen);
            uiPos += uiDirLen;
            memcpy(aOut[iCount] + uiPos, szEscaped, uiNameLen);
            uiPos += uiNameLen;
            if (bIsDir)
            {
                aOut[iCount][uiPos++] = '/';
            }
            aOut[iCount][uiPos] = '\0';
        }

        iCount++;
    }

    closedir(pDir);
    return iCount;
}

/* ------------------------------------------------------------------
 * Public colour API
 * ------------------------------------------------------------------ */

static void line_set_colors(st_bool_t bColors)
{
    /* -- [LINE]45. Store the ANSI color-output flag -- */
    g_line_ptCtx.bColors = bColors;
}

static st_bool_t line_get_colors(void)
{
    /* -- [LINE]46. Return the current ANSI color-output flag -- */
    return g_line_ptCtx.bColors;
}

/* ------------------------------------------------------------------
 * Thread-safe selected path accessors
 * ------------------------------------------------------------------ */

st_error_t line_set_selected(const char     *szPath)
{
    /* -- [LINE]47. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    if (g_line_ptCtx.ptSelectedMutex != NULL)
    {
        platform_mutex_lock(g_line_ptCtx.ptSelectedMutex);
    }

    /* -- [LINE]48. Mutex-protected set: NULL clears, else copies (bounded) -- */
    if (szPath == NULL)
    {
        g_line_ptCtx.szSelected[0] = '\0';
    }
    else
    {
        strncpy(g_line_ptCtx.szSelected, szPath, ST_MAX_PATH - 1);
        g_line_ptCtx.szSelected[ST_MAX_PATH - 1] = '\0';
    }

    if (g_line_ptCtx.ptSelectedMutex != NULL)
    {
        platform_mutex_unlock(g_line_ptCtx.ptSelectedMutex);
    }

    return ST_NO_ERROR;
}

st_error_t line_get_selected(char                 *szBuf,
                             size_t                uiLen)
{
    /* -- [LINE]49. Reject a NULL/zero-length output buffer -- */
    if (szBuf == NULL || uiLen == 0)
    {
        LOG_ERROR("NULL parameter or uiLen==0");
        return ST_ERROR;
    }

    /* -- [LINE]50. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    if (g_line_ptCtx.ptSelectedMutex != NULL)
    {
        platform_mutex_lock(
            (st_mutex_t *)g_line_ptCtx.ptSelectedMutex);
    }

    /* -- [LINE]51. Mutex-protected read: copy szSelected into caller buffer -- */
    strncpy(szBuf, g_line_ptCtx.szSelected, uiLen - 1);
    szBuf[uiLen - 1] = '\0';

    if (g_line_ptCtx.ptSelectedMutex != NULL)
    {
        platform_mutex_unlock(
            (st_mutex_t *)g_line_ptCtx.ptSelectedMutex);
    }

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Command handlers
 * ------------------------------------------------------------------ */

/*
 * line_cmd_help() - Handler for the 'help' command: print the command
 * table and the key shortcut summary.
 *
 * Parameters:
 *   ptParsed [IN] : parsed command (argv[0] == "help"/"h")
 *
 * Returns:
 *   ST_NO_ERROR
 *   ST_ERROR - NULL parameter
 *
 * This helper is currently called by:
 *  - line_dispatch() - "help"/"h" command
 */
static st_error_t line_cmd_help(const parsed_cmd_t *ptParsed)
{
    size_t uiCmdCount;
    size_t uiIdx;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]112. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]113. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]114. Extra arguments are warned about, not fatal -- */
    if (ptParsed->iArgc > 1)
    {
        line_print_warning("help: ignoring extra arguments");
    }

    /* -- [LINE]115. Print the banner and one row per registered command -- */
    uiCmdCount = ST_ARRAY_SIZE(g_line_aCmds);

    printf("\n");
    printf("%s%s  %s %s  -  %s\n%s\n",
           c_bold(), c_cyan(),
           ST_APP_NAME, ST_APP_VERSION, ST_APP_DESC,
           c_reset());

    printf("  %-12s %-4s  %-22s  %s\n",
           "Command", "Key", "Usage", "Description");
    printf("  %-12s %-4s  %-22s  %s\n",
           "------------", "----",
           "----------------------",
           "-------------------------------------");

    for (uiIdx = 0; uiIdx < uiCmdCount; uiIdx++)
    {
        const cmd_entry_t *ptEntry;
        ptEntry = &g_line_aCmds[uiIdx];
        printf("  %s%-12s%s %-4s  %s%-22s%s  %s\n",
               c_green(), ptEntry->szFull, c_reset(),
               ptEntry->szShort,
               c_gray(), ptEntry->szSynopsis, c_reset(),
               ptEntry->szHelp);
    }

    printf("\n");
    printf("  %sCTRL+<key> shortcuts available for most commands.\n"
           "  UP/DOWN navigate history.  TAB completes commands\n"
           "  (1st word) or file/dir paths (further words).\n"
           "  Ghost text (dim) previews the first candidate.%s\n\n",
           c_gray(), c_reset());

    LOG_INFO("help displayed");
    return ST_NO_ERROR;
}

/*
 * line_cmd_quit() - Handler for the 'quit' command: request shutdown of
 * the console loop.
 *
 * Parameters:
 *   ptParsed [IN] : parsed command (argv[0] == "quit"/"q")
 *
 * Returns:
 *   ST_NO_ERROR
 *   ST_ERROR - NULL parameter
 *
 * This helper is currently called by:
 *  - line_dispatch() - "quit"/"q" command
 */
static st_error_t line_cmd_quit(const parsed_cmd_t *ptParsed)
{
    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]116. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]117. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]118. Extra arguments are warned about, not fatal -- */
    if (ptParsed->iArgc > 1)
    {
        line_print_warning("quit: ignoring extra arguments");
    }

    /* -- [LINE]119. Print farewell and request the console loop to stop -- */
    line_print_msg("Goodbye. The Atari ST lives on...");
    g_line_ptCtx.bRunning = ST_FALSE;

    LOG_INFO("quit requested");
    return ST_NO_ERROR;
}

static st_error_t line_cmd_trace(const parsed_cmd_t *ptParsed)
{
    st_error_t  eResult;
    const char *szArg;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]7. Invalid parameter returns an error -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]8. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]9. 'trace' with no option toggle the GUI status -- */
    if (ptParsed->iArgc == 1)
    {
        if (trace_is_open() == ST_TRUE)
        {
            eResult = trace_gui_close();
            if (eResult != ST_NO_ERROR)
            {
                line_print_error("trace: close failed");
                return ST_ERROR;
            }
            line_print_msg("Trace console closed.");
        }
        else
        {
            eResult = trace_gui_open();
            if (eResult != ST_NO_ERROR)
            {
                line_print_error("trace: open failed");
                return ST_ERROR;
            }
        }
        return ST_NO_ERROR;
    }

    /* -- [LINE]10. 'trace' with option does not toggle the GUI -- */
    szArg = ptParsed->aszArgv[1];

    if (strcmp(szArg, "clear") == 0)
    {
        /* -- [LINE]11. 'trace clear' empties the GUI View -- */
		if (ptParsed->iArgc > 2)
        {
            line_print_warning(
                "trace clear: ignoring extra arguments");
        }
        trace_clear();
        line_print_msg("Trace: buffer cleared.");
    }
    else if (strcmp(szArg, "level") == 0)
    {
        /* -- [LINE]12. 'trace level' filters the GUI View -- */
        const char  *szLevel;
        log_level_t  eNewLevel;

        if (ptParsed->iArgc < 3)
        {
            line_print_warning(
                "trace level: expected all|info|error|todo");
            return ST_NO_ERROR;
        }

        szLevel = ptParsed->aszArgv[2];

        /* -- [LINE]13. trace level filters are incremental -- */
		/* -- P57: todo < error < info < all. */
        if (strcmp(szLevel, "all") == 0)
        {
            eNewLevel = LOG_LEVEL_TRACE;
        }
        else if (strcmp(szLevel, "info") == 0)
        {
            eNewLevel = LOG_LEVEL_INFO;
        }
        else if (strcmp(szLevel, "error") == 0)
        {
            eNewLevel = LOG_LEVEL_ERROR;
        }
        else if (strcmp(szLevel, "todo") == 0)
        {
            eNewLevel = LOG_LEVEL_TODO;
        }
        else
        {
            line_print_warning(
                "trace level: unknown level '%s'  "
                "- use: all|info|error|todo",
                szLevel);
            return ST_NO_ERROR;
        }

        trace_set_view_level(eNewLevel);
        /* Normalise display name: always show canonical name */
        {
            const char *szCanon;
            switch (eNewLevel)
            {
                case LOG_LEVEL_TRACE: szCanon = "all";   break;
                case LOG_LEVEL_INFO:  szCanon = "info";  break;
                case LOG_LEVEL_ERROR: szCanon = "error"; break;
                default:              szCanon = "todo";  break;
            }
            line_print_msg("Trace: view level set to '%s'", szCanon);
        }
    }
    else
    {
        /* -- [LINE]14. trace unknown option are discarded -- */
		line_print_warning(
            "trace: unknown argument '%s'  "
            "- use: trace | trace clear | trace level all|info|error|todo",
            szArg);
    }

    return ST_NO_ERROR;
}

static st_error_t line_cmd_dir(const parsed_cmd_t *ptParsed)
{
    char        szSelPath[ST_MAX_PATH];
    const char *szPath;
    st_bool_t   bShowHidden;
    st_bool_t   bSelectOnly;
    st_bool_t   bUnselectOnly;
    st_error_t  eResult;
    st_u64_t    ptCtx;
    file_stat_t tStat;
    int         iArg;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]15. Invalid parameter returns an error -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]16. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    bShowHidden   = ST_FALSE;
    bSelectOnly   = ST_FALSE;
    bUnselectOnly = ST_FALSE;
    szPath        = NULL;
    szSelPath[0]  = '\0';

    /* -- [LINE]17. Check 'dir' options (-a/--select/--unselect) and set path -- */
    for (iArg = 1; iArg < ptParsed->iArgc; iArg++)
    {
        if (strcmp(ptParsed->aszArgv[iArg], "-a") == 0)
        {
            bShowHidden = ST_TRUE;
        }
        else if (strcmp(ptParsed->aszArgv[iArg], "--select") == 0)
        {
            bSelectOnly = ST_TRUE;
            if (iArg + 1 < ptParsed->iArgc)
            {
                strncpy(szSelPath, ptParsed->aszArgv[iArg + 1],
                        ST_MAX_PATH - 1);
                szSelPath[ST_MAX_PATH - 1] = '\0';
                iArg++;
            }
        }
        else if (strcmp(ptParsed->aszArgv[iArg], "--unselect") == 0)
        {
            bUnselectOnly = ST_TRUE;
        }
        else if (szPath == NULL)
        {
            szPath = ptParsed->aszArgv[iArg];
        }
        else
        {
            line_print_warning("dir: ignoring extra argument '%s'",
                               ptParsed->aszArgv[iArg]);
        }
    }

    /* -- [LINE]18. 'dir --select <path>' sets szSelected headlessly -- */
    /* P50: path is selected without opening a window -- */
    if (bSelectOnly)
    {
        if (szSelPath[0] == '\0')
        {
            line_print_warning("dir --select: path argument required.");
            return ST_NO_ERROR;
        }
        memset(&tStat, 0, sizeof(tStat));
        eResult = file_stat(szSelPath, &tStat);
        if (eResult != ST_NO_ERROR || !tStat.bExists)
        {
            line_print_error("dir --select: '%s': not found.", szSelPath);
            return ST_NO_ERROR;
        }
        line_set_selected(szSelPath);
        line_print_msg("Selected: %s", szSelPath);
        line_update_console_title();
        return ST_NO_ERROR;
    }

    /* -- [LINE]22. 'dir --unselect' clears szSelected headlessly (P70) -- */
    /* P70: third means of resetting a selection, usable from a script
     * without opening a window.  Also clears the open dir view's green
     * (P11) indicator so the GUI stays consistent with the console. */
    if (bUnselectOnly)
    {
        line_set_selected("");
        if (g_line_ptCtx.ptDirView != NULL)
        {
            g_line_ptCtx.ptDirView->szLastSelected[0] = '\0';
            gui_invalidate(g_line_ptCtx.ptDirView->hWnd);
        }
        line_print_msg("Selection cleared.");
        line_update_console_title();
        return ST_NO_ERROR;
    }

    /* -- [LINE]19. 'dir' closes any previously open view before opening a new one -- */
    if (g_line_ptCtx.ptDirView != NULL)
    {
        LOG_TODO("See P69: Allow managing several 'dir' open GUI to compare folders");

        /* BUG-09: save history before closing so ALT+← works across
         * successive dir commands. */
        memcpy(g_line_aDirNavHist, g_line_ptCtx.ptDirView->aszNavHistory,
               sizeof(g_line_aDirNavHist));
        g_line_iDirNavHistHead  = g_line_ptCtx.ptDirView->iNavHistHead;
        g_line_iDirNavHistCount = g_line_ptCtx.ptDirView->iNavHistCount;

        ptCtx = dir_close(&g_line_ptCtx.ptDirView);
        if (ptCtx == ST_ERROR)
        {
            LOG_ERROR("dir: could not close previous view");
        }
        g_line_ptCtx.ptDirView = NULL;
        g_line_ptCtx.ptDirCtx = (dir_context_t*)ptCtx;
    }

    /* -- [LINE]20. 'dir -a' opens the view with hidden files shown -- */
    ptCtx = dir_open(szPath, (st_u64_t)&g_line_ptCtx, bShowHidden, &g_line_ptCtx.ptDirView);
    if (ptCtx == ST_ERROR)
    {
        line_print_error("dir: failed to open view for '%s'",
                         szPath ? szPath : "(cwd)");
        return ST_ERROR;
    }
    g_line_ptCtx.ptDirCtx = (dir_context_t*)ptCtx;

    /* BUG-09: restore previous history and append the newly opened path.
     * dir_open() seeds aszNavHistory[0] with szRoot, head=0, count=1.
     * We insert [prev_history] before the new root, then add new root at
     * iNewHead.  If history is full the oldest entry is silently dropped.
     *
     * BUG fixed 2026-07-18: re-opening the SAME path as the current
     * history head (e.g. 'dir -a <path>' issued right after
     * 'dir <path>', or any repeated 'dir' with no actual navigation in
     * between) used to push a duplicate entry every time, inflating
     * iNavHistHead/iNavHistCount on every re-invocation even though the
     * effective location never changed. Only append when szNewRoot
     * differs from the restored head entry. */
    /* -- [LINE]21. Manage 'dir' navigation history -- */
    if (g_line_iDirNavHistHead >= 0)
    {
        int iNewHead;
        int i;
        char szNewRoot[ST_MAX_PATH];

        strncpy(szNewRoot, g_line_ptCtx.ptDirView->aszNavHistory[0],
                ST_MAX_PATH - 1);
        szNewRoot[ST_MAX_PATH - 1] = '\0';

        if (strcmp(szNewRoot, g_line_aDirNavHist[g_line_iDirNavHistHead])
            == 0)
        {
            for (i = 0; i <= g_line_iDirNavHistHead
            &&   i < DIR_NAV_HIST_MAX; i++)
            {
                strncpy(g_line_ptCtx.ptDirView->aszNavHistory[i],
                        g_line_aDirNavHist[i], ST_MAX_PATH - 1);
                g_line_ptCtx.ptDirView->aszNavHistory[i][ST_MAX_PATH - 1] =
                    '\0';
            }
            g_line_ptCtx.ptDirView->iNavHistHead  = g_line_iDirNavHistHead;
            g_line_ptCtx.ptDirView->iNavHistCount = g_line_iDirNavHistCount;
        }
        else
        {
            iNewHead = g_line_iDirNavHistHead + 1;
            if (iNewHead >= DIR_NAV_HIST_MAX)
                iNewHead = DIR_NAV_HIST_MAX - 1;

            for (i = 0; i <= g_line_iDirNavHistHead && i < iNewHead; i++)
            {
                strncpy(g_line_ptCtx.ptDirView->aszNavHistory[i],
                        g_line_aDirNavHist[i], ST_MAX_PATH - 1);
                g_line_ptCtx.ptDirView->aszNavHistory[i][ST_MAX_PATH - 1] =
                    '\0';
            }
            strncpy(g_line_ptCtx.ptDirView->aszNavHistory[iNewHead],
                    szNewRoot, ST_MAX_PATH - 1);
            g_line_ptCtx.ptDirView->aszNavHistory[iNewHead][ST_MAX_PATH - 1] =
                '\0';
            g_line_ptCtx.ptDirView->iNavHistHead  = iNewHead;
            g_line_ptCtx.ptDirView->iNavHistCount = iNewHead + 1;
        }
    }


    line_print_msg("Directory view opened%s%s%s.",
                   szPath ? " for "              : "",
                   szPath ? szPath               : "",
                   bShowHidden ? " (showing hidden files)" : "");
    return ST_NO_ERROR;
}

static st_error_t line_cmd_colors(const parsed_cmd_t *ptParsed)
{
    const char *szArg;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]65. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]66. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]67. No argument: toggle the current state -- */
    if (ptParsed->iArgc == 1)
    {
        /* Toggle */
        line_set_colors(line_get_colors() == ST_TRUE ? ST_FALSE : ST_TRUE);
        line_print_msg("Colors: %s",
                       line_get_colors() == ST_TRUE ? "ON" : "OFF");
        return ST_NO_ERROR;
    }

    szArg = ptParsed->aszArgv[1];

    /* -- [LINE]68. Extra arguments beyond the first are warned about, not fatal -- */
    if (ptParsed->iArgc > 2)
    {
        line_print_warning(
            "colors: ignoring extra arguments after '%s'", szArg);
    }

    /* -- [LINE]69. 'colors on'/'colors off' force the state; unknown arg only warns -- */
    if (strcmp(szArg, "on") == 0)
    {
        line_set_colors(ST_TRUE);
        line_print_msg("Colors: ON");
    }
    else if (strcmp(szArg, "off") == 0)
    {
        line_set_colors(ST_FALSE);
        line_print_msg("Colors: OFF");
    }
    else
    {
        line_print_warning(
            "colors: unknown argument '%s'  "
            "- use: colors | colors on | colors off",
            szArg);
    }

    return ST_NO_ERROR;
}

static st_error_t line_cmd_load(const parsed_cmd_t *ptParsed)
{
    char        szPath[ST_MAX_PATH];
    char        szSel[ST_MAX_PATH];
    file_stat_t tStat;
    st_error_t  eResult;
    int         i;
    const load_context_t *ptLoadCtx;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    szPath[0] = '\0';

    /* Collect first non-option argument as path */
    for (i = 1; i < ptParsed->iArgc; i++)
    {
        if (ptParsed->aszArgv[i][0] != '-')
        {
            strncpy(szPath, ptParsed->aszArgv[i], ST_MAX_PATH - 1);
            szPath[ST_MAX_PATH - 1] = '\0';
            break;
        }
    }

    /* Fall back to the dir-selected path when no explicit argument */
    if (szPath[0] == '\0')
    {
        szSel[0] = '\0';
        line_get_selected(szSel, sizeof(szSel));
        if (szSel[0] != '\0')
        {
            strncpy(szPath, szSel, ST_MAX_PATH - 1);
            szPath[ST_MAX_PATH - 1] = '\0';
        }
    }

    if (szPath[0] == '\0')
    {
        line_print_msg("No file selected. Provide a path or select a "
                       "file with 'dir'.");
        return ST_NO_ERROR;
    }

    /* Stat the target to provide user-friendly rejection messages */
    memset(&tStat, 0, sizeof(tStat));
    eResult = file_stat(szPath, &tStat);
    if (eResult != ST_NO_ERROR)
    {
        line_print_error("Cannot stat '%s'.", szPath);
        return ST_NO_ERROR;
    }

    if (!tStat.bExists)
    {
        line_print_error("'%s': file not found.", szPath);
        return ST_NO_ERROR;
    }

    if (tStat.bIsDir)
    {
        line_print_warning("'%s' is a directory. Use 'mount' to work "
                            "with directories.", szPath);
        return ST_NO_ERROR;
    }

    if (strcmp(tStat.szExt, "st")  == 0
     || strcmp(tStat.szExt, "msa") == 0
     || strcmp(tStat.szExt, "stx") == 0)
    {
        line_print_warning("'%s' is a disk image. Use 'mount' to work "
                            "with disk images.", szPath);
        return ST_NO_ERROR;
    }

    /* Attempt load into emulated ST RAM */
    eResult = load_file(szPath);
    if (eResult != ST_NO_ERROR)
    {
        line_print_error("Failed to load '%s'. See trace for details.",
                         szPath);
        return ST_NO_ERROR;
    }

    ptLoadCtx = load_get_context();
    if (ptLoadCtx->eType == LOAD_TYPE_PRG)
    {
        line_print_msg("Loaded PRG '%s' at ST:0x%06X "
                       "(.text=%u .data=%u .bss=%u, %u fixup(s)).",
                       szPath,
                       (unsigned)ptLoadCtx->uiLoadAddr,
                       (unsigned)ptLoadCtx->uiTextSize,
                       (unsigned)ptLoadCtx->uiDataSize,
                       (unsigned)ptLoadCtx->uiBssSize,
                       (unsigned)ptLoadCtx->uiFixupCount);
    }
    else
    {
        line_print_msg("Loaded '%s' at ST:0x%06X (%u bytes).",
                       szPath,
                       (unsigned)ptLoadCtx->uiLoadAddr,
                       (unsigned)ptLoadCtx->uiSize);
    }

    line_update_console_title();
    return ST_NO_ERROR;
}

/* line_cmd_edit() — open text or binary editor on a file.
 * UC8: routes text files to edit_txt; binary/image = stub. */
static st_error_t line_cmd_edit(const parsed_cmd_t *ptParsed)
{
    char        szPath[ST_MAX_PATH];
    char        szSel[ST_MAX_PATH];
    file_stat_t tStat;
    st_error_t  eResult;
    st_bool_t   bForceHex;
    int         i;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* edit backup [on|off] — toggle backup-on-open setting */
    if (ptParsed->iArgc >= 2
     && strcmp(ptParsed->aszArgv[1], "backup") == 0)
    {
        st_bool_t bVal;

        if (ptParsed->iArgc >= 3)
        {
            if (strcmp(ptParsed->aszArgv[2], "on") == 0)
                bVal = ST_TRUE;
            else if (strcmp(ptParsed->aszArgv[2], "off") == 0)
                bVal = ST_FALSE;
            else
            {
                line_print_warning(
                    "edit backup: expected 'on' or 'off'.");
                return ST_NO_ERROR;
            }
        }
        else
        {
            bVal = edit_txt_get_backup() ? ST_FALSE : ST_TRUE;
        }
        edit_txt_set_backup(bVal);
        line_print_msg(bVal
            ? "edit backup: on (timestamped .bak on open)."
            : "edit backup: off.");
        return ST_NO_ERROR;
    }

    bForceHex = ST_FALSE;
    szPath[0] = '\0';
    for (i = 1; i < ptParsed->iArgc; i++)
    {
        if (strcmp(ptParsed->aszArgv[i], "-h") == 0
         || strcmp(ptParsed->aszArgv[i], "--hex") == 0)
        {
            bForceHex = ST_TRUE;
        }
        else if (ptParsed->aszArgv[i][0] != '-')
        {
            strncpy(szPath, ptParsed->aszArgv[i], ST_MAX_PATH - 1);
            szPath[ST_MAX_PATH - 1] = '\0';
        }
    }

    if (szPath[0] == '\0')
    {
        szSel[0] = '\0';
        line_get_selected(szSel, sizeof(szSel));
        if (szSel[0] != '\0')
        {
            strncpy(szPath, szSel, ST_MAX_PATH - 1);
            szPath[ST_MAX_PATH - 1] = '\0';
        }
    }

    if (szPath[0] == '\0')
    {
        line_print_msg("No file selected. Provide a path or select a "
                       "file with 'dir'.");
        return ST_NO_ERROR;
    }

    memset(&tStat, 0, sizeof(tStat));
    eResult = file_stat(szPath, &tStat);
    if (eResult != ST_NO_ERROR)
    {
        line_print_error("Cannot stat '%s'.", szPath);
        return ST_NO_ERROR;
    }
    if (!tStat.bExists)
    {
        line_print_error("'%s': file not found.", szPath);
        return ST_NO_ERROR;
    }
    if (tStat.bIsDir)
    {
        line_print_warning("'%s' is a directory — use dir.", szPath);
        return ST_NO_ERROR;
    }

    /* Force hex mode (-h / --hex) or recognised binary extensions → hex */
    if (bForceHex
     || strcmp(tStat.szExt, "prg") == 0
     || strcmp(tStat.szExt, "ttp") == 0
     || strcmp(tStat.szExt, "tos") == 0
     || strcmp(tStat.szExt, "bin") == 0
     || strcmp(tStat.szExt, "raw") == 0
     || strcmp(tStat.szExt, "st")  == 0
     || strcmp(tStat.szExt, "msa") == 0
     || strcmp(tStat.szExt, "stx") == 0)
    {
        if (g_line_ptCtx.ptEditHexView != NULL)
        {
            eResult = edit_hex_close(&g_line_ptCtx.ptEditHexView);
            if (eResult != ST_NO_ERROR)
                line_print_warning(
                    "edit: could not close previous hex view");
            g_line_ptCtx.ptEditHexView = NULL;
        }
        eResult = edit_hex_open(szPath, &g_line_ptCtx.ptEditHexView);
        if (eResult != ST_NO_ERROR)
        {
            line_print_error("edit: failed to open '%s'.", szPath);
            return ST_NO_ERROR;
        }
        line_print_msg("Hex-editing '%s' (%zu bytes).",
                       szPath,
                       g_line_ptCtx.ptEditHexView
                       ? g_line_ptCtx.ptEditHexView->uiSize : (size_t)0);
        line_update_console_title();
        return ST_NO_ERROR;
    }

    /* All other files → text editor */
    if (g_line_ptCtx.ptEditTxtView != NULL)
    {
        eResult = edit_txt_close(&g_line_ptCtx.ptEditTxtView);
        if (eResult != ST_NO_ERROR)
            line_print_warning("edit: could not close previous view");
        g_line_ptCtx.ptEditTxtView = NULL;
    }

    eResult = edit_txt_open(szPath, &g_line_ptCtx.ptEditTxtView);
    if (eResult != ST_NO_ERROR)
    {
        line_print_error("edit: failed to open '%s'.", szPath);
        return ST_NO_ERROR;
    }

    line_print_msg("Editing '%s' (%d lines).",
                   szPath,
                   g_line_ptCtx.ptEditTxtView
                   ? g_line_ptCtx.ptEditTxtView->iLineCount : 0);
    line_update_console_title();
    return ST_NO_ERROR;
}

/*
 * line_cmd_where() - Handler for the 'where' command: print the working
 * directory and the currently selected path.
 *
 * Parameters:
 *   ptParsed [IN] : parsed command (argv[0] == "where"/"w")
 *
 * Returns:
 *   ST_NO_ERROR
 *   ST_ERROR - NULL parameter
 *
 * This helper is currently called by:
 *  - line_dispatch() - "where"/"w" command
 */
static st_error_t line_cmd_where(const parsed_cmd_t *ptParsed)
{
    char szSel[ST_MAX_PATH];

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]120. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]121. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]122. Extra arguments are warned about, not fatal -- */
    if (ptParsed->iArgc > 1)
    {
        line_print_warning("where: ignoring extra arguments");
    }

    /* -- [LINE]123. Print the working directory -- */
    line_print_msg("Working directory : %s%s%s",
                   c_cyan(), g_line_ptCtx.szCwd, c_reset());

    szSel[0] = '\0';
    line_get_selected(szSel, sizeof(szSel));

    /* -- [LINE]124. Print the selected path, or '(none)' if empty -- */
    if (szSel[0] != '\0')
    {
        line_print_msg("Selected          : %s%s%s",
                       c_green(), szSel, c_reset());
    }
    else
    {
        line_print_msg("Selected          : %s(none)%s",
                       c_gray(), c_reset());
    }

    LOG_INFO("where: cwd='%s' sel='%s'", g_line_ptCtx.szCwd, szSel);
    return ST_NO_ERROR;
}

/*
 * line_cmd_info() - Handler for the 'info' command: print the
 * application status dashboard (cwd, selection, trace, colors, history,
 * mounted disk, loaded binary).
 *
 * Parameters:
 *   ptParsed [IN] : parsed command (argv[0] == "info"/"n")
 *
 * Returns:
 *   ST_NO_ERROR
 *   ST_ERROR - NULL parameter
 *
 * This helper is currently called by:
 *  - line_dispatch() - "info"/"n" command
 */
static st_error_t line_cmd_info(const parsed_cmd_t *ptParsed)
{
    char szSel[ST_MAX_PATH];

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]125. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]126. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]127. Extra arguments are warned about, not fatal -- */
    if (ptParsed->iArgc > 1)
    {
        line_print_warning("info: ignoring extra arguments");
    }

    szSel[0] = '\0';
    line_get_selected(szSel, sizeof(szSel));

    printf("\n");
    printf("%s%s  === ST4Ever %s Status ===\n%s",
           c_bold(), c_cyan(), ST_APP_VERSION, c_reset());

    line_print_msg("Working dir  : %s%s%s",
                   c_cyan(), g_line_ptCtx.szCwd, c_reset());

    /* -- [LINE]128. Print the selected path, or '(none)' if empty -- */
    if (szSel[0] != '\0')
    {
        line_print_msg("Selected     : %s%s%s",
                       c_green(), szSel, c_reset());
    }
    else
    {
        line_print_msg("Selected     : %s(none)%s",
                       c_gray(), c_reset());
    }

    /* -- [LINE]129. Print trace/colors/history status lines -- */
    line_print_msg("Trace        : %s%s%s%s",
                   trace_is_open() ? c_green() : c_gray(),
                   trace_is_open() ? "open" : "closed",
                   c_reset());

    line_print_msg("Colors       : %s%s%s",
                   g_line_ptCtx.bColors ? c_green() : c_gray(),
                   g_line_ptCtx.bColors ? "on" : "off",
                   c_reset());

    line_print_msg("History      : %d entr%s",
                   line_history_count(),
                   line_history_count() == 1 ? "y" : "ies");

    /* Stubs — future UCs */
    line_print_msg("Disk mounted : %s(none)%s", c_gray(), c_reset());

    /* -- [LINE]130. Print the loaded-binary status line -- */
    {
        const load_context_t *ptLoadCtx = load_get_context();
        if (ptLoadCtx->bLoaded)
        {
            if (ptLoadCtx->eType == LOAD_TYPE_PRG)
            {
                line_print_msg("Binary       : %s%s%s (PRG, ST:0x%06X, "
                               ".text=%u .data=%u .bss=%u, %u fixup(s))",
                               c_green(),
                               line_path_basename(ptLoadCtx->szPath),
                               c_reset(),
                               (unsigned)ptLoadCtx->uiLoadAddr,
                               (unsigned)ptLoadCtx->uiTextSize,
                               (unsigned)ptLoadCtx->uiDataSize,
                               (unsigned)ptLoadCtx->uiBssSize,
                               (unsigned)ptLoadCtx->uiFixupCount);
            }
            else
            {
                line_print_msg("Binary       : %s%s%s (binary, ST:0x%06X, "
                               "%u bytes)",
                               c_green(),
                               line_path_basename(ptLoadCtx->szPath),
                               c_reset(),
                               (unsigned)ptLoadCtx->uiLoadAddr,
                               (unsigned)ptLoadCtx->uiSize);
            }
        }
        else
        {
            line_print_msg("Binary       : %s(none)%s",
                           c_gray(), c_reset());
        }
    }

    printf("\n");

    LOG_INFO("info: displayed dashboard");
    return ST_NO_ERROR;
}

static st_error_t line_cmd_history(const parsed_cmd_t *ptParsed)
{
    int  iCount;
    int  iN;
    int  iStart;
    int  iVirt;
    char szEntry[ST_MAX_CMD];

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]72. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]73. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    iCount = line_history_count();
    iN     = 10; /* default: last 10 entries */

    /* -- [LINE]74. Invalid count argument warns and returns without listing -- */
    if (ptParsed->iArgc > 1)
    {
        iN = atoi(ptParsed->aszArgv[1]);
        if (iN <= 0)
        {
            line_print_warning("history: invalid count '%s'",
                               ptParsed->aszArgv[1]);
            return ST_NO_ERROR;
        }
    }

    if (ptParsed->iArgc > 2)
    {
        line_print_warning("history: ignoring extra arguments");
    }

    /* -- [LINE]75. Empty history prints a placeholder instead of a list -- */
    if (iCount == 0)
    {
        line_print_msg("(no history)");
        return ST_NO_ERROR;
    }

    if (iN > iCount)
    {
        iN = iCount;
    }

    iStart = iCount - iN;

    /* -- [LINE]76. Clamp count to available entries, list virtual index range -- */
    for (iVirt = iStart; iVirt < iCount; iVirt++)
    {
        if (line_history_get(iVirt, szEntry, sizeof(szEntry))
                == ST_NO_ERROR)
        {
            line_print_msg("  %s%3d%s  %s",
                   c_gray(), iVirt + 1, c_reset(), szEntry);
        }
    }

    LOG_INFO("history: displayed %d/%d entries", iN, iCount);
    return ST_NO_ERROR;
}

static st_error_t line_cmd_execute(const parsed_cmd_t *ptParsed)
{
    const load_context_t *ptLoadCtx;
    char                szSelected[ST_MAX_PATH];
    st_error_t          eResult;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* If a session is already open, close it first */
    if (exec_is_open())
    {
        exec_close();
    }

    /* Determine the target: explicit arg > selected > loaded */
    if (ptParsed->iArgc >= 2)
    {
        /* Explicit file argument: load it first */
        eResult = load_file(ptParsed->aszArgv[1]);
        if (eResult != ST_NO_ERROR)
        {
            line_print_error("execute: cannot load '%s'",
                             ptParsed->aszArgv[1]);
            return ST_NO_ERROR;
        }
    }
    else
    {
        /* No argument: check current selection */
        szSelected[0] = '\0';
        line_get_selected(szSelected, sizeof(szSelected));
        if (szSelected[0] != '\0')
        {
            eResult = load_file(szSelected);
            if (eResult != ST_NO_ERROR)
            {
                line_print_error("execute: cannot load '%s'",
                                 szSelected);
                return ST_NO_ERROR;
            }
        }
    }

    /* Check that a PRG is now loaded */
    ptLoadCtx = load_get_context();
    if (!ptLoadCtx->bLoaded)
    {
        line_print_error(
            "execute: no program loaded — use 'load <file>' first");
        return ST_NO_ERROR;
    }
    if (ptLoadCtx->eType != LOAD_TYPE_PRG)
    {
        line_print_error(
            "execute: loaded file is not an Atari ST PRG");
        return ST_NO_ERROR;
    }

    /* Open the execution session */
    eResult = exec_open(ptLoadCtx->szPath, ptLoadCtx->uiLoadAddr);
    if (eResult != ST_NO_ERROR)
    {
        line_print_error("execute: failed to open execution session");
        return ST_NO_ERROR;
    }

    line_print_msg("execute: session opened — use monitor window "
                   "[F5=Step F6=Run F7=Reset ESC=Quit]");
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * line_cmd_mount / line_cmd_umount (UC18.1)
 * ------------------------------------------------------------------ */

static st_error_t line_cmd_mount(const parsed_cmd_t *ptParsed)
{
    char        szPath[ST_MAX_PATH];
    char        szSel[ST_MAX_PATH];
    file_stat_t tStat;
    int         iKey;
    int         iArgIdx;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* Collect path: explicit arg > selected file > cwd (confirmation) */
    szPath[0] = '\0';
    for (iArgIdx = 1; iArgIdx < ptParsed->iArgc; iArgIdx++)
    {
        if (szPath[0] == '\0' &&
            ptParsed->aszArgv[iArgIdx][0] != '-')
        {
            strncpy(szPath, ptParsed->aszArgv[iArgIdx],
                    ST_MAX_PATH - 1);
            szPath[ST_MAX_PATH - 1] = '\0';
        }
    }

    if (szPath[0] == '\0')
    {
        szSel[0] = '\0';
        line_get_selected(szSel, sizeof(szSel));
        if (szSel[0] != '\0')
        {
            strncpy(szPath, szSel, ST_MAX_PATH - 1);
            szPath[ST_MAX_PATH - 1] = '\0';
        }
        else
        {
            /* Use cwd — ask for confirmation */
            line_print_msg("Mount '%s'? (y/n): ", g_line_ptCtx.szCwd);
            fflush(stdout);
            iKey = 0;
            if (console_read_key(&iKey) != ST_NO_ERROR ||
                (iKey != (int)'y' && iKey != (int)'Y'))
            {
                printf("\n");
                line_print_msg("Mount cancelled.");
                return ST_NO_ERROR;
            }
            printf("\n");
            strncpy(szPath, g_line_ptCtx.szCwd, ST_MAX_PATH - 1);
            szPath[ST_MAX_PATH - 1] = '\0';
        }
    }

    /* Reject plain files that belong to other commands */
    memset(&tStat, 0, sizeof(tStat));
    if (file_stat(szPath, &tStat) == ST_NO_ERROR && tStat.bExists)
    {
        if (!tStat.bIsDir &&
            strcmp(tStat.szExt, "st")   != 0 &&
            strcmp(tStat.szExt, "msa")  != 0)
        {
            line_print_warning("'%s' is not a directory or disk image — "
                               "use 'load' for executables.", szPath);
            return ST_NO_ERROR;
        }
    }

    /* Close any existing mount view first */
    if (g_line_ptCtx.ptMountView != NULL)
    {
        mount_view_close(&g_line_ptCtx.ptMountView);
        g_line_ptCtx.ptMountView = NULL;
    }

    if (mount_view_open(szPath, g_line_ptCtx.bRunning, &g_line_ptCtx.ptMountView) != ST_NO_ERROR)
    {
        line_print_error("mount failed for '%s'.", szPath);
        return ST_NO_ERROR;
    }

    line_print_msg("Mounted '%s' — %d file(s) on A:\\.",
                   szPath, g_line_ptCtx.ptMountView->iEntryCount);
    line_update_console_title();
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * image — create or save a .st/.msa disk image  (P58 --in/--out)
 *
 * Source resolution priority:
 *   1. --in <path>         explicit source
 *   2. mounted view        if g_line_ptCtx.ptMountView != NULL and no --in
 *   3. selected file/dir   from console context
 *   4. cwd                 last fallback (directory→image only)
 *
 * Output resolution priority:
 *   1. --out <path>        explicit output
 *   2. derived from source (convert: replace extension)
 *   3. ./disk.EXT or ./disk[N] (auto-numbered)
 * ------------------------------------------------------------------ */

/* Helper: check if szPath extension matches .st or .msa */
static int line_is_disk_path(const char *szPath)
{
    const char *szDot = strrchr(szPath, '.');
    return (szDot != NULL &&
            (strcmp(szDot, ".st")  == 0 ||
             strcmp(szDot, ".ST")  == 0 ||
             strcmp(szDot, ".msa") == 0 ||
             strcmp(szDot, ".MSA") == 0));
}

static st_error_t line_cmd_image(const parsed_cmd_t *ptParsed)
{
    mount_view_t    *ptTmpView  = NULL;
    image_st_t      *ptConvImg  = NULL;
    char             szIn[ST_MAX_PATH];   /* --in source path        */
    char             szOut[ST_MAX_PATH];  /* --out destination path  */
    char             szCwdBuf[ST_MAX_PATH];
    char             szAutoDst[ST_MAX_PATH];
    file_stat_t      tStat;
    mount_save_fmt_t eFmt       = MOUNT_SAVE_ST;
    st_bool_t        bBootable  = ST_FALSE;
    st_bool_t        bHaveIn    = ST_FALSE;
    st_bool_t        bHaveOut   = ST_FALSE;
    st_bool_t        bExtractDir = ST_FALSE;
    st_bool_t        bHaveFmt   = ST_FALSE;
    const char      *szExt;
    const char      *szDot;
    size_t           uiCwdLen;
    size_t           uiBaseLen;
    int              iExtNum;
    int              i;
    st_error_t       eResult;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    szIn[0]  = '\0';
    szOut[0] = '\0';

    /* ---- argument parsing ----------------------------------------- */
    for (i = 1; i < ptParsed->iArgc; i++)
    {
        if (strcmp(ptParsed->aszArgv[i], "--msa") == 0)
        {
            eFmt = MOUNT_SAVE_MSA;
            bHaveFmt = ST_TRUE;
        }
        else if (strcmp(ptParsed->aszArgv[i], "--st") == 0)
        {
            eFmt = MOUNT_SAVE_ST;
            bHaveFmt = ST_TRUE;
        }
        else if (strcmp(ptParsed->aszArgv[i], "--dir") == 0)
        {
            bExtractDir = ST_TRUE;
        }
        else if (strcmp(ptParsed->aszArgv[i], "--bootable") == 0)
        {
            bBootable = ST_TRUE;
        }
        else if (strcmp(ptParsed->aszArgv[i], "--in") == 0)
        {
            if (i + 1 < ptParsed->iArgc)
            {
                strncpy(szIn, ptParsed->aszArgv[++i], ST_MAX_PATH - 1);
                szIn[ST_MAX_PATH - 1] = '\0';
                bHaveIn = ST_TRUE;
            }
            else
            {
                line_print_warning("image: --in requires a path argument.");
                return ST_NO_ERROR;
            }
        }
        else if (strcmp(ptParsed->aszArgv[i], "--out") == 0)
        {
            if (i + 1 < ptParsed->iArgc)
            {
                strncpy(szOut, ptParsed->aszArgv[++i], ST_MAX_PATH - 1);
                szOut[ST_MAX_PATH - 1] = '\0';
                bHaveOut = ST_TRUE;
            }
            else
            {
                line_print_warning("image: --out requires a path argument.");
                return ST_NO_ERROR;
            }
        }
        else if (ptParsed->aszArgv[i][0] != '-')
        {
            /* P58: positional argument is ambiguous — require --in/--out */
            line_print_warning(
                "image: '%s' is ambiguous. "
                "Use --in <source> or --out <dest>.",
                ptParsed->aszArgv[i]);
            return ST_NO_ERROR;
        }
        else
        {
            line_print_warning("image: unknown option '%s'",
                               ptParsed->aszArgv[i]);
        }
    }

    /* ---- require at least one format/action flag ------------------- */
    if (!bHaveFmt && !bExtractDir)
    {
        line_print_warning(
            "image: specify --st, --msa, or --dir.  "
            "Examples:\n"
            "  image --st                  save mounted disk as disk.st\n"
            "  image --msa                 save mounted disk as disk.msa\n"
            "  image --dir                 extract mounted disk to ./disk/\n"
            "  image --in x.msa --st       convert x.msa to x.st\n"
            "  image --in mydir --msa      pack directory into disk.msa\n"
            "  image --st --out game.st    save mounted disk as game.st");
        return ST_NO_ERROR;
    }

    /* ---- cwd buffer (used for default output names) ---------------- */
    strncpy(szCwdBuf, g_line_ptCtx.szCwd, ST_MAX_PATH - 1);
    szCwdBuf[ST_MAX_PATH - 1] = '\0';
    uiCwdLen = strlen(szCwdBuf);
    if (uiCwdLen > 0 &&
        szCwdBuf[uiCwdLen - 1] != '/' &&
        szCwdBuf[uiCwdLen - 1] != '\\')
    {
        szCwdBuf[uiCwdLen]     = '/';
        szCwdBuf[uiCwdLen + 1] = '\0';
    }

    szExt = (eFmt == MOUNT_SAVE_MSA) ? "msa" : "st";

    /* ---- resolve source -------------------------------------------- */
    /* Priority: --in > mounted view > selected */
    if (!bHaveIn)
    {
        if (g_line_ptCtx.ptMountView == NULL)
        {
            /* No --in and no mounted view: fall back to selected */
            line_get_selected(szIn, ST_MAX_PATH);
            if (szIn[0] != '\0')
                bHaveIn = ST_TRUE;
        }
        /* else: mounted view is the implicit source — szIn stays empty,
         * g_line_ptCtx.ptMountView is used directly below.                   */
    }

    /* ---- Case: --dir extraction ------------------------------------ */
    if (bExtractDir)
    {
        /* Determine output directory */
        if (bHaveOut)
        {
            strncpy(szAutoDst, szOut, ST_MAX_PATH - 1);
            szAutoDst[ST_MAX_PATH - 1] = '\0';
        }
        else
        {
            snprintf(szAutoDst, sizeof(szAutoDst) + 4, "%sdisk", szCwdBuf);
            memset(&tStat, 0, sizeof(tStat));
            if (file_stat(szAutoDst, &tStat) == ST_NO_ERROR
             && tStat.bExists)
            {
                for (iExtNum = 2; iExtNum <= 99; iExtNum++)
                {
                    snprintf(szAutoDst, sizeof(szAutoDst) + 8,
                             "%sdisk%d", szCwdBuf, iExtNum);
                    memset(&tStat, 0, sizeof(tStat));
                    if (file_stat(szAutoDst, &tStat) != ST_NO_ERROR
                     || !tStat.bExists)
                        break;
                }
            }
        }

        /* Source: explicitly specified --in file */
        if (bHaveIn && line_is_disk_path(szIn))
        {
            memset(&tStat, 0, sizeof(tStat));
            if (file_stat(szIn, &tStat) != ST_NO_ERROR ||
                !tStat.bExists || tStat.bIsDir)
            {
                line_print_error("image --dir: source not found: '%s'", szIn);
                return ST_NO_ERROR;
            }
            eResult = mount_view_open(szIn, g_line_ptCtx.bRunning, &ptTmpView);
            if (eResult != ST_NO_ERROR || ptTmpView == NULL)
            {
                line_print_error("image --dir: failed to open disk '%s'",
                                 szIn);
                return ST_NO_ERROR;
            }
            eResult = mount_save_image(ptTmpView, MOUNT_SAVE_DIR, szAutoDst);
            mount_view_close(&ptTmpView);
        }
        else if (!bHaveIn && g_line_ptCtx.ptMountView != NULL)
        {
            /* Source: currently mounted image */
            eResult = mount_save_image(g_line_ptCtx.ptMountView,
                                       MOUNT_SAVE_DIR, szAutoDst);
        }
        else
        {
            line_print_warning(
                "image --dir: no source. "
                "Use --in <disk.st|msa> or open a disk with 'mount'.");
            return ST_NO_ERROR;
        }

        if (eResult == ST_NO_ERROR)
            line_print_msg("Extracted to: %s", szAutoDst);
        else
            line_print_error("Extraction failed.");
        return ST_NO_ERROR;
    }

    /* ---- Case: save / convert / pack ------------------------------- */
    /* Sub-case A: mounted view is the source */
    if (!bHaveIn && g_line_ptCtx.ptMountView != NULL)
    {
        if (!bHaveOut)
            snprintf(szOut, sizeof(szOut), "%.*sdisk.%s",
                     (int)(sizeof(szOut) - 9), szCwdBuf, szExt);
        if (bBootable)
            mount_make_bootable(g_line_ptCtx.ptMountView->ptImg);
        eResult = mount_save_image(g_line_ptCtx.ptMountView, eFmt, szOut);
        if (eResult == ST_NO_ERROR)
            line_print_msg("Image saved: %s", szOut);
        else
            line_print_error("Failed to save image.");
        line_update_console_title();
        return ST_NO_ERROR;
    }

    /* Sub-case B: --in is a disk file → file-to-file conversion */
    if (bHaveIn && line_is_disk_path(szIn))
    {
        memset(&tStat, 0, sizeof(tStat));
        if (file_stat(szIn, &tStat) != ST_NO_ERROR ||
            !tStat.bExists || tStat.bIsDir)
        {
            line_print_error("image: source not found: '%s'", szIn);
            return ST_NO_ERROR;
        }

        /* Default output: replace extension of source */
        if (!bHaveOut)
        {
            szDot = strrchr(szIn, '.');
            uiBaseLen = (szDot != NULL) ? (size_t)(szDot - szIn)
                                         : strlen(szIn);
            snprintf(szOut, sizeof(szOut), "%.*s.%s",
                     (int)uiBaseLen, szIn, szExt);
        }

        szDot = strrchr(szIn, '.');
        if (szDot != NULL &&
            (strcmp(szDot, ".st") == 0 || strcmp(szDot, ".ST") == 0))
            eResult = image_st_load(szIn, &ptConvImg);
        else
            eResult = image_msa_load(szIn, &ptConvImg);

        if (eResult != ST_NO_ERROR || ptConvImg == NULL)
        {
            line_print_error("image: failed to load '%s'", szIn);
            return ST_NO_ERROR;
        }

        if (bBootable)
            mount_make_bootable(ptConvImg);

        if (eFmt == MOUNT_SAVE_MSA)
            eResult = image_msa_save(ptConvImg, szOut);
        else
            eResult = image_st_save(ptConvImg, szOut);

        image_st_close(&ptConvImg);

        if (eResult == ST_NO_ERROR)
            line_print_msg("Image saved: %s", szOut);
        else
            line_print_error("Failed to save image.");

        line_update_console_title();
        return ST_NO_ERROR;
    }

    /* Sub-case C: --in is a directory (or fallback to selected/cwd) */
    {
        char szSrcDir[ST_MAX_PATH];

        if (bHaveIn)
        {
            strncpy(szSrcDir, szIn, ST_MAX_PATH - 1);
            szSrcDir[ST_MAX_PATH - 1] = '\0';
        }
        else if (szIn[0] != '\0') /* selected path from context */
        {
            strncpy(szSrcDir, szIn, ST_MAX_PATH - 1);
            szSrcDir[ST_MAX_PATH - 1] = '\0';
        }
        else
        {
            strncpy(szSrcDir, g_line_ptCtx.szCwd, ST_MAX_PATH - 1);
            szSrcDir[ST_MAX_PATH - 1] = '\0';
        }

        memset(&tStat, 0, sizeof(tStat));
        if (file_stat(szSrcDir, &tStat) != ST_NO_ERROR ||
            !tStat.bExists || !tStat.bIsDir)
        {
            line_print_warning(
                "image: no valid source. "
                "Use --in <dir|disk> or mount a disk first.");
            return ST_NO_ERROR;
        }

        if (!bHaveOut)
            snprintf(szOut, sizeof(szOut), "%.*sdisk.%s",
                     (int)(sizeof(szOut) - 9), szCwdBuf, szExt);

        eResult = mount_view_open(szSrcDir, g_line_ptCtx.bRunning, &ptTmpView);
        if (eResult != ST_NO_ERROR || ptTmpView == NULL)
        {
            line_print_error("image: failed to pack '%s'", szSrcDir);
            return ST_NO_ERROR;
        }

        if (bBootable)
            mount_make_bootable(ptTmpView->ptImg);

        eResult = mount_save_image(ptTmpView, eFmt, szOut);
        mount_view_close(&ptTmpView);

        if (eResult == ST_NO_ERROR)
            line_print_msg("Image saved: %s", szOut);
        else
            line_print_error("Failed to save image.");

        line_update_console_title();
        return ST_NO_ERROR;
    }
}

/* ------------------------------------------------------------------
 * UC20A: st2msa / msa2st batch conversion
 * ------------------------------------------------------------------ */

/*
 * Conversion direction context passed to the file_list_dir callback.
 */
typedef struct
{
    const char *szSrcExt;   /* source extension without dot: "st" | "msa" */
    const char *szDstExt;   /* dest   extension without dot: "msa"| "st"  */
    int         iConverted;
    int         iFailed;
} conv_ctx_t;

/*
 * line_conv_replace_ext() - Build output path by replacing the
 * extension of szSrc with szNewExt.
 *
 * Parameters:
 *   szSrc    [in]  : Source path ("foo/bar.st").
 *   szNewExt [in]  : New extension without dot ("msa").
 *   szOut    [out] : Destination buffer.
 *   uiOutLen [in]  : Buffer size.
 */
static void line_conv_replace_ext(const char *szSrc,
                                   const char *szNewExt,
                                   char       *szOut,
                                   size_t      uiOutLen)
{
    const char *pDot;
    size_t      uiBase;

    pDot = strrchr(szSrc, '.');
    if (pDot == NULL)
    {
        snprintf(szOut, uiOutLen, "%s.%s", szSrc, szNewExt);
        return;
    }
    uiBase = (size_t)(pDot - szSrc);
    snprintf(szOut, uiOutLen, "%.*s.%s", (int)uiBase, szSrc, szNewExt);
}

/*
 * line_conv_one() - Convert a single image file.
 *
 * Reads szSrcPath, writes szDstPath using the codec indicated by
 * szSrcExt/szDstExt.  Returns ST_NO_ERROR on success.
 */
static st_error_t line_conv_one(const char *szSrcPath,
                                 const char *szDstPath,
                                 const char *szSrcExt,
                                 const char *szDstExt)
{
    image_st_t *ptImg = NULL;
    st_error_t  eRet  = ST_ERROR;

    ST_UNUSED(szDstExt);  /* codec selected by szSrcExt, szDstExt unused */

    if (strcmp(szSrcExt, "st") == 0)
    {
        if (image_st_load(szSrcPath, &ptImg) != ST_NO_ERROR)
        {
            LOG_ERROR("st2msa: load failed: %s", szSrcPath);
            return ST_ERROR;
        }
        eRet = image_msa_save(ptImg, szDstPath);
        if (eRet != ST_NO_ERROR)
            LOG_ERROR("st2msa: save failed: %s", szDstPath);
    }
    else
    {
        if (image_msa_load(szSrcPath, &ptImg) != ST_NO_ERROR)
        {
            LOG_ERROR("msa2st: load failed: %s", szSrcPath);
            return ST_ERROR;
        }
        eRet = image_st_save(ptImg, szDstPath);
        if (eRet != ST_NO_ERROR)
            LOG_ERROR("msa2st: save failed: %s", szDstPath);
    }

    image_st_close(&ptImg);
    return eRet;
}

/* Recursive-capable variant using a nested struct */
typedef struct
{
    conv_ctx_t *ptConv;
    st_bool_t   bRecurse;
} conv_rec_ctx_t;

static void line_conv_rec_cb(const char        *szFullPath,
                              const char        *szName,
                              const file_stat_t *ptStat,
                              void              *pCtx);

static void line_conv_dir_rec(const char *szDir,
                               conv_ctx_t *ptConv,
                               st_bool_t   bRecurse)
{
    conv_rec_ctx_t tRec;

    tRec.ptConv   = ptConv;
    tRec.bRecurse = bRecurse;

    file_list_dir(szDir, ST_TRUE, line_conv_rec_cb, &tRec);
}

static void line_conv_rec_cb(const char        *szFullPath,
                              const char        *szName,
                              const file_stat_t *ptStat,
                              void              *pCtx)
{
    conv_rec_ctx_t *ptRec  = (conv_rec_ctx_t *)pCtx;
    conv_ctx_t     *ptConv = ptRec->ptConv;
    char            szDst[ST_MAX_PATH];
    file_stat_t     tStat;

    ST_UNUSED(szName);

    if (ptStat->bIsDir)
    {
        if (ptRec->bRecurse)
            line_conv_dir_rec(szFullPath, ptConv, ST_TRUE);
        return;
    }

    memset(&tStat, 0, sizeof(tStat));
    if (file_stat(szFullPath, &tStat) != ST_NO_ERROR)
        return;

    if (strcmp(tStat.szExt, ptConv->szSrcExt) != 0)
        return;

    line_conv_replace_ext(szFullPath, ptConv->szDstExt,
                          szDst, sizeof(szDst));

    line_print_msg("  %s -> %s", szFullPath, szDst);

    if (line_conv_one(szFullPath, szDst,
                      ptConv->szSrcExt, ptConv->szDstExt)
        == ST_NO_ERROR)
        ptConv->iConverted++;
    else
    {
        line_print_error("  FAILED: %s", szFullPath);
        ptConv->iFailed++;
    }
}

/*
 * line_cmd_convert() - Shared implementation for st2msa and msa2st.
 */
static st_error_t line_cmd_convert(const parsed_cmd_t *ptParsed,
                                    const char         *szSrcExt,
                                    const char         *szDstExt)
{
    char       szSrcPath[ST_MAX_PATH];
    char       szDstPath[ST_MAX_PATH];
    char       szDirPath[ST_MAX_PATH];
    char       szSel[ST_MAX_PATH];
    file_stat_t tStat;
    conv_ctx_t  tConv;
    st_bool_t   bAll     = ST_FALSE;
    st_bool_t   bRecurse = ST_FALSE;
    int         i;

    szSrcPath[0] = '\0';
    szDirPath[0] = '\0';

    
    LOG_TRACE("szSrcExt=%s szDstExt=%s ptParsed=%p", 
               szSrcExt, szDstExt, (void *)ptParsed);

    if (szSrcExt == NULL || szDstExt == NULL ||ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    
    /* Parse flags */
    for (i = 1; i < ptParsed->iArgc; i++)
    {
        if (strcmp(ptParsed->aszArgv[i], "--all") == 0)
        {
            bAll = ST_TRUE;
        }
        else if (strcmp(ptParsed->aszArgv[i], "-r") == 0)
        {
            bRecurse = ST_TRUE;
        }
        else if (strcmp(ptParsed->aszArgv[i], "--dir") == 0)
        {
            if (i + 1 < ptParsed->iArgc)
            {
                strncpy(szDirPath, ptParsed->aszArgv[i + 1],
                        sizeof(szDirPath) - 1);
                i++;
            }
            else
                line_print_warning("--dir requires a path argument.");
        }
        else
        {
            /* positional = source file path */
            if (szSrcPath[0] == '\0')
                strncpy(szSrcPath, ptParsed->aszArgv[i],
                        sizeof(szSrcPath) - 1);
            else
                line_print_warning("Extra argument ignored: %s",
                                   ptParsed->aszArgv[i]);
        }
    }

    /* --all mode: convert all matching files in a directory */
    if (bAll)
    {
        /* Resolve directory: --dir > positional > selected > cwd */
        if (szDirPath[0] != '\0')
        {
            /* explicit --dir already set */
        }
        else if (szSrcPath[0] != '\0')
        {
            strncpy(szDirPath, szSrcPath, sizeof(szDirPath) - 1);
        }
        else
        {
            line_get_selected(szSel, sizeof(szSel));
            if (szSel[0] != '\0')
            {
                memset(&tStat, 0, sizeof(tStat));
                file_stat(szSel, &tStat);
                if (tStat.bIsDir)
                    strncpy(szDirPath, szSel, sizeof(szDirPath) - 1);
                else
                    strncpy(szDirPath, g_line_ptCtx.szCwd,
                            sizeof(szDirPath) - 1);
            }
            else
                strncpy(szDirPath, g_line_ptCtx.szCwd,
                        sizeof(szDirPath) - 1);
        }

        memset(&tStat, 0, sizeof(tStat));
        if (file_stat(szDirPath, &tStat) != ST_NO_ERROR
        ||  !tStat.bExists || !tStat.bIsDir)
        {
            line_print_error("Not a directory: %s", szDirPath);
            return ST_NO_ERROR;
        }

        memset(&tConv, 0, sizeof(tConv));
        tConv.szSrcExt   = szSrcExt;
        tConv.szDstExt   = szDstExt;
        tConv.iConverted = 0;
        tConv.iFailed    = 0;

        line_print_msg("Converting .%s -> .%s in: %s%s",
                       szSrcExt, szDstExt, szDirPath,
                       bRecurse ? " (recursive)" : "");

        line_conv_dir_rec(szDirPath, &tConv, bRecurse);

        line_print_msg("Done: %d converted, %d failed.",
                       tConv.iConverted, tConv.iFailed);

        if (tConv.iFailed > 0)
            LOG_INFO("%d conversion failure(s) in %s", tConv.iFailed,
                     szDirPath);
        return ST_NO_ERROR;
    }

    /* Single-file mode */
    if (szSrcPath[0] == '\0')
    {
        line_get_selected(szSel, sizeof(szSel));
        if (szSel[0] != '\0')
            strncpy(szSrcPath, szSel, sizeof(szSrcPath) - 1);
    }

    if (szSrcPath[0] == '\0')
    {
        line_print_warning(
            "No file specified.  Select a .%s file with 'dir' "
            "or provide a path, or use --all to convert a directory.",
            szSrcExt);
        return ST_NO_ERROR;
    }

    memset(&tStat, 0, sizeof(tStat));
    if (file_stat(szSrcPath, &tStat) != ST_NO_ERROR
    ||  !tStat.bExists)
    {
        line_print_error("File not found: %s", szSrcPath);
        return ST_NO_ERROR;
    }
    if (tStat.bIsDir)
    {
        line_print_warning(
            "Path is a directory.  Use --all to convert all .%s "
            "files in a directory.", szSrcExt);
        return ST_NO_ERROR;
    }
    if (strcmp(tStat.szExt, szSrcExt) != 0)
    {
        line_print_warning("File is not a .%s image: %s",
                           szSrcExt, szSrcPath);
        return ST_NO_ERROR;
    }

    line_conv_replace_ext(szSrcPath, szDstExt,
                          szDstPath, sizeof(szDstPath));

    line_print_msg("%s -> %s", szSrcPath, szDstPath);

    if (line_conv_one(szSrcPath, szDstPath, szSrcExt, szDstExt)
        == ST_NO_ERROR)
        line_print_msg("Done.");
    else
        line_print_error("Conversion failed.");

    return ST_NO_ERROR;
}

static st_error_t line_cmd_st2msa(const parsed_cmd_t *ptParsed)
{
    return line_cmd_convert(ptParsed, "st", "msa");
}

static st_error_t line_cmd_msa2st(const parsed_cmd_t *ptParsed)
{
    return line_cmd_convert(ptParsed, "msa", "st");
}

/* ------------------------------------------------------------------
 * Dispatch table  (indexed by cmd_id_t value)
 * ------------------------------------------------------------------ */

/* Forward declaration — defined after line_read_rich() */
static st_error_t line_cmd_script(const parsed_cmd_t *ptParsed);

typedef st_error_t (*cmd_handler_fn)(const parsed_cmd_t *);

static const cmd_handler_fn g_line_aHandlers[CMD_COUNT] =
{
    /* CMD_NONE    (0) */ NULL,
    /* CMD_HELP       */ line_cmd_help,
    /* CMD_QUIT       */ line_cmd_quit,
    /* CMD_DIR        */ line_cmd_dir,
    /* CMD_LOAD       */ line_cmd_load,
    /* CMD_EDIT       */ line_cmd_edit,
    /* CMD_IMAGE      */ line_cmd_image,
    /* CMD_MOUNT      */ line_cmd_mount,
    /* CMD_WHERE      */ line_cmd_where,
    /* CMD_TRACE      */ line_cmd_trace,
    /* CMD_EXECUTE    */ line_cmd_execute,
    /* CMD_COLORS     */ line_cmd_colors,
    /* CMD_INFO       */ line_cmd_info,
    /* CMD_HISTORY    */ line_cmd_history,
    /* CMD_ST2MSA     */ line_cmd_st2msa,
    /* CMD_MSA2ST     */ line_cmd_msa2st,
    /* CMD_SCRIPT     */ line_cmd_script,
};

static void line_reap_closed_views(void)
{
    /* -- [LINE]23. Detect self-closed view windows and finish their teardown -- */
    st_bool_t bOpen;

    if (g_line_ptCtx.ptDirView != NULL)
    {
        bOpen = ST_TRUE;
        gui_is_window_open(g_line_ptCtx.ptDirView->hWnd, &bOpen);
        if (bOpen == ST_FALSE)
        {
            st_u64_t eResult = dir_close(&g_line_ptCtx.ptDirView);
            if (eResult == ST_ERROR)
            {
                line_print_warning("dir: could not close previous view");
            }
            g_line_ptCtx.ptDirView = NULL;
            g_line_ptCtx.ptDirCtx = (dir_context_t*)eResult;
        }
    }

    if (g_line_ptCtx.ptEditTxtView != NULL)
    {
        bOpen = ST_TRUE;
        gui_is_window_open(g_line_ptCtx.ptEditTxtView->hWnd, &bOpen);
        if (bOpen == ST_FALSE)
        {
            edit_txt_close(&g_line_ptCtx.ptEditTxtView);
        }
    }

    if (g_line_ptCtx.ptEditHexView != NULL)
    {
        bOpen = ST_TRUE;
        gui_is_window_open(g_line_ptCtx.ptEditHexView->hWnd, &bOpen);
        if (bOpen == ST_FALSE)
        {
            edit_hex_close(&g_line_ptCtx.ptEditHexView);
        }
    }

    if (g_line_ptCtx.ptMountView != NULL)
    {
        bOpen = ST_TRUE;
        gui_is_window_open(g_line_ptCtx.ptMountView->hWnd, &bOpen);
        if (bOpen == ST_FALSE)
        {
            mount_view_close(&g_line_ptCtx.ptMountView);
        }
    }

    trace_reap_if_closed();
    exec_reap_if_closed();
}

/*
 * line_dispatch() - Reap self-closed views, then route a parsed command
 * to its handler in g_line_aHandlers[].
 *
 * Parameters:
 *   ptParsed [IN] : parsed command (eCmd/argv[]/argc)
 *
 * Returns:
 *   ST_NO_ERROR - CMD_NONE, CMD_UNKNOWN, or the handler's own result
 *   ST_ERROR    - NULL parameter, not initialized, or internal
 *                 inconsistency (out-of-range id / NULL handler slot)
 *
 * This helper is currently called by:
 *  - line_exec_script_line() - one line of a script/--script file
 *  - line_run() - one line typed interactively
 */
static st_error_t line_dispatch(const parsed_cmd_t *ptParsed)
{
    cmd_handler_fn pfnHandler;
    st_error_t     eResult;

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]131. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]132. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]24. Reap any view whose window self-closed since the last command -- */
    line_reap_closed_views();

    /* -- [LINE]133. CMD_NONE (blank input): silently do nothing -- */
    if (ptParsed->eCmd == CMD_NONE)
    {
        return ST_NO_ERROR;
    }

    /* -- [LINE]134. CMD_UNKNOWN: warn and log, do not treat as fatal -- */
    if (ptParsed->eCmd == CMD_UNKNOWN)
    {
        line_print_warning(
            "Unknown command '%s'.  Type 'help' for a list.",
            ptParsed->iArgc > 0 ? ptParsed->aszArgv[0] : "");
        LOG_INFO("unknown command: '%s'",
                 ptParsed->iArgc > 0 ? ptParsed->aszArgv[0] : "");
        return ST_NO_ERROR;
    }

    /* -- [LINE]135. Reject a command id outside g_line_aHandlers[] bounds -- */
    if ((int)ptParsed->eCmd <= 0
    ||  (int)ptParsed->eCmd >= (int)CMD_COUNT)
    {
        LOG_ERROR("command id out of range: %d",
                  (int)ptParsed->eCmd);
        return ST_ERROR;
    }

    /* -- [LINE]136. Look up the handler for this command id -- */
    pfnHandler = g_line_aHandlers[(int)ptParsed->eCmd];
    /* -- [LINE]137. Reject a command id with no registered handler -- */
    if (pfnHandler == NULL)
    {
        LOG_ERROR("NULL handler for command id %d",
                  (int)ptParsed->eCmd);
        return ST_ERROR;
    }

    /* -- [LINE]138. Call the handler and propagate/report its result -- */
    eResult = pfnHandler(ptParsed);
    if (eResult != ST_NO_ERROR)
    {
        LOG_ERROR("handler for '%s' returned ST_ERROR",
                  ptParsed->iArgc > 0 ? ptParsed->aszArgv[0] : "?");
    }

    return eResult;
}

/* ------------------------------------------------------------------
 * Rich line editor — helpers
 * ------------------------------------------------------------------ */

/*
 * line_build_prompt() - Build the contextual prompt string.
 *
 * Format: ST4Ever [T][basename]>
 * [T] shown when trace is open; [basename] when a file is selected.
 *
 * Parameters:
 *   szOut [OUT] : buffer receiving the NUL-terminated prompt
 *   uiMax [IN]  : size of szOut in bytes
 *
 * Returns:
 *   Void
 *
 * This helper is currently called by:
 *  - line_redraw() - run at each line redrawing, e.g. ghost text
 *  - line_read_rich() - run at each prompt rendering (raw terminal loop)
 */
static void line_build_prompt(char                 *szOut,
                               size_t                uiMax)
{
    char       szSel[ST_MAX_PATH];
    const char *pBase;
    size_t     uiPos;
    int        iRet;

    /* -- [LINE]139. Reject a NULL/zero-length output buffer -- */
    if (szOut == NULL || uiMax == 0)
    {
        return;
    }

    /* -- [LINE]140. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return;
    }

    /* -- [LINE]141. Base: coloured app name -- */
    iRet = snprintf(szOut, uiMax, "%s%s%s%s",
                    c_bold(), c_green(), ST_APP_NAME, c_reset());
    uiPos = (iRet > 0 && (size_t)iRet < uiMax) ? (size_t)iRet : uiMax - 1;

    /* -- [LINE]142. Append the [T] indicator when trace is open -- */
    if (trace_is_open() == ST_TRUE)
    {
        iRet = snprintf(szOut + uiPos, uiMax - uiPos,
                        "%s[T]%s", c_gray(), c_reset());
        if (iRet > 0 && (size_t)iRet < uiMax - uiPos)
        {
            uiPos += (size_t)iRet;
        }
    }

    /* -- [LINE]143. Append the [basename] indicator when a file is selected -- */
    szSel[0] = '\0';
    line_get_selected(szSel, sizeof(szSel));
    if (szSel[0] != '\0')
    {
        pBase = line_path_basename(szSel);
        if (pBase != NULL && pBase[0] != '\0')
        {
            iRet = snprintf(szOut + uiPos, uiMax - uiPos,
                            "%s[%.20s]%s",
                            c_gray(), pBase, c_reset());
            if (iRet > 0 && (size_t)iRet < uiMax - uiPos)
            {
                uiPos += (size_t)iRet;
            }
        }
    }

    /* -- [LINE]144. Append the closing "> " -- */
    snprintf(szOut + uiPos, uiMax - uiPos, "> ");
}

/*
 * line_redraw() - Erase the current terminal line and redraw the
 * contextual prompt + buffer, with optional ghost text at cursor.
 *
 * Ghost text (szGhost) is shown in DIM colour at the cursor position
 * to preview a completion candidate.  Pass NULL for no ghost.
 *
 * Parameters:
 *   szBuf    [IN] : line buffer content (not NUL-terminated assumption -
 *                   uiLen is authoritative)
 *   uiLen    [IN] : total length of szBuf
 *   uiCursor [IN] : cursor position within szBuf
 *   szGhost  [IN] : dim completion preview at cursor, or NULL for none
 *
 * Returns:
 *   Void
 *
 * This helper is currently called by:
 *  - line_read_rich() - run at each line redrawing, e.g. ghost text
 *  - line_shortcut() - redraws the shortcut command before committing it
 */
static void line_redraw( const char           *szBuf,
                         size_t                uiLen,
                         size_t                uiCursor,
                         const char           *szGhost)
{
    char   szPrompt[256];
    size_t uiGhostLen;
    size_t uiMoveBack;

    /* -- [LINE]145. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return;
    }

    /* -- [LINE]146. Erase the line and redraw the prompt + text before cursor -- */
    line_build_prompt(szPrompt, sizeof(szPrompt));

    printf("\r\033[2K%s", szPrompt);

    if (uiCursor > 0)
    {
        fwrite(szBuf, 1, uiCursor, stdout);
    }

    /* -- [LINE]147. Ghost text at cursor (dim), only when colors are on -- */
    uiGhostLen = 0;
    if (szGhost != NULL && szGhost[0] != '\0' && g_line_ptCtx.bColors)
    {
        uiGhostLen = strlen(szGhost);
        printf("%s%s%s", c_dim(), szGhost, c_reset());
    }

    /* -- [LINE]148. Text after cursor, then reposition the cursor back -- */
    if (uiLen > uiCursor)
    {
        fwrite(szBuf + uiCursor, 1, uiLen - uiCursor, stdout);
    }

    uiMoveBack = (uiLen - uiCursor) + uiGhostLen;
    if (uiMoveBack > 0)
    {
        printf("\033[%dD", (int)uiMoveBack);
    }

    fflush(stdout);
}

/*
 * line_shortcut() - Fill szBuf with a command name, redraw it as if
 * the user typed it, emit newline, and return ST_NO_ERROR to commit.
 *
 * Parameters:
 *   szBuf [OUT] : line buffer to fill with szCmd (ST_MAX_CMD capacity)
 *   szCmd [IN]  : command name to commit (e.g. "quit", "help")
 *
 * Returns:
 *   ST_NO_ERROR
 *   ST_ERROR - not initialized
 *
 * This helper is currently called by:
 *  - line_read_rich() - CTRL+<key> shortcuts (quit/help/trace/dir/load/
 *    edit/mount/where/execute)
 */
static st_error_t line_shortcut(char                 *szBuf,
                                const char           *szCmd)
{
    size_t uiLen;

    /* -- [LINE]149. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]150. Fill the buffer, redraw it, commit with a newline -- */
    strncpy(szBuf, szCmd, ST_MAX_CMD - 1);
    szBuf[ST_MAX_CMD - 1] = '\0';
    uiLen = strlen(szBuf);
    line_redraw(szBuf, uiLen, uiLen, NULL);
    printf("\n");
    fflush(stdout);
    return ST_NO_ERROR;
}

/*
 * line_read_rich() - Read one command line using the raw line editor.
 *
 * Features: printable char insert, cursor movement, deletion, ESC
 * clear, CTRL shortcuts, history UP/DOWN, TAB completion with ghost
 * text.
 *
 * Adds the committed line to the history ring (non-empty only).
 *
 * Returns:
 *   ST_NO_ERROR  line committed in szBuf.
 *   ST_ERROR     stdin closed (EOF) or fatal read error.
 */
static st_error_t line_read_rich(char           *szBuf)
{
    /* Editing state */
    size_t     uiLen;
    size_t     uiCursor;
    int        iKey;
    st_error_t eResult;

    /* History browse state */
    char  szSavedInput[ST_MAX_CMD];
    int   iHistBrowse;    /* -1 = editing, >=0 = browsing entry idx  */
    int   iHistCount;
    int   iNewBrowse;

    /* Completion state */
    char       aaCompleteCands[LINE_COMPLETE_MAX][ST_MAX_PATH];
    int        iCompleteCount;
    int        iCompleteCur;   /* -1 = not in completion mode         */
    size_t     uiCompletePrefixLen;
    char       szGhost[ST_MAX_PATH];
    char       szPrefix[ST_MAX_CMD];
    size_t     uiTokenStart;
    size_t     uiScanIdx;
    st_bool_t  bIsFirstToken;
    const char *szFull;
    const char *szSuffix;
    size_t     uiSuffixLen;

    /* Prompt change detection for CON_KEY_TIMEOUT */
    char  szLastPrompt[256];

    /* Initialise */
    uiLen    = 0;
    uiCursor = 0;
    memset(szBuf, 0, ST_MAX_CMD);

    memset(szSavedInput, 0, sizeof(szSavedInput));
    iHistBrowse = -1;

    iCompleteCount      = 0;
    iCompleteCur        = -1;
    uiCompletePrefixLen = 0;
    szGhost[0]          = '\0';
    szLastPrompt[0]     = '\0';

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* Show initial empty prompt */
    line_redraw(szBuf, uiLen, uiCursor, NULL);
    line_build_prompt(szLastPrompt, sizeof(szLastPrompt));

    for (;;)
    {
        eResult = console_read_key(&iKey);
        if (eResult != ST_NO_ERROR || iKey == CON_KEY_EOF)
        {
            printf("\n");
            fflush(stdout);
            return ST_ERROR;
        }

        /* Timeout (200 ms, no keystroke): refresh prompt only when
         * the [T] or [file] indicators have actually changed.
         * Skipping the redraw when nothing changed prevents the cursor
         * from flickering while TAB ghost text is displayed. */
        if (iKey == CON_KEY_TIMEOUT)
        {
            char szNewPrompt[256];
            line_build_prompt(szNewPrompt, sizeof(szNewPrompt));
            if (strcmp(szNewPrompt, szLastPrompt) != 0)
            {
                strncpy(szLastPrompt, szNewPrompt, sizeof(szLastPrompt) - 1);
                szLastPrompt[sizeof(szLastPrompt) - 1] = '\0';
                line_redraw(szBuf, uiLen, uiCursor,
                            iCompleteCur >= 0 ? szGhost : NULL);
            }
            continue;
        }

        /* Clear completion state on any key that is not TAB */
        if (iKey != CON_KEY_TAB)
        {
            iCompleteCur = -1;
            szGhost[0]   = '\0';
        }

        /* ---- ENTER ------------------------------------------ */
        if (iKey == CON_KEY_ENTER || iKey == '\n')
        {
            if (uiLen > 0)
            {
                line_history_add(szBuf);
            }
            iHistBrowse = -1;
            printf("\n");
            fflush(stdout);
            return ST_NO_ERROR;
        }

        /* ---- ESC: clear buffer ------------------------------ */
        if (iKey == CON_KEY_ESC)
        {
            uiLen    = 0;
            uiCursor = 0;
            memset(szBuf, 0, ST_MAX_CMD);
            iHistBrowse = -1;
            line_redraw(szBuf, uiLen, uiCursor, NULL);
            continue;
        }

        /* ---- CTRL+C: cancel or quit if buffer empty --------- */
        if (iKey == CON_KEY_CTRL_C)
        {
            if (uiLen > 0)
            {
                uiLen    = 0;
                uiCursor = 0;
                memset(szBuf, 0, ST_MAX_CMD);
                iHistBrowse = -1;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            else
            {
                return line_shortcut(szBuf, "quit");
            }
            continue;
        }

        /* ---- CTRL shortcuts: instant dispatch --------------- */
        if (iKey == CON_KEY_CTRL_Q)
        {
            return line_shortcut(szBuf, "quit");
        }
        if (iKey == CON_KEY_CTRL_H)
        {
            return line_shortcut(szBuf, "help");
        }
        if (iKey == CON_KEY_CTRL_T)
        {
            return line_shortcut(szBuf, "trace");
        }
        if (iKey == CON_KEY_CTRL_D)
        {
            return line_shortcut(szBuf, "dir");
        }
        if (iKey == CON_KEY_CTRL_L)
        {
            return line_shortcut(szBuf, "load");
        }
        if (iKey == CON_KEY_CTRL_E)
        {
            return line_shortcut(szBuf, "edit");
        }
        if (iKey == CON_KEY_CTRL_O)
        {
            return line_shortcut(szBuf, "mount");
        }
        if (iKey == CON_KEY_CTRL_W)
        {
            return line_shortcut(szBuf, "where");
        }
        if (iKey == CON_KEY_CTRL_X)
        {
            return line_shortcut(szBuf, "execute");
        }

        /* ---- TAB: completion -------------------------------- */
        if (iKey == CON_KEY_TAB)
        {
            if (iCompleteCur == -1)
            {
                /* Start new completion session.
                 * Scan for the start of the current token, treating
                 * backslash-escaped spaces (\<space>) as non-separators. */
                uiTokenStart  = 0;
                bIsFirstToken = ST_TRUE;
                uiScanIdx     = 0;
                while (uiScanIdx < uiCursor)
                {
                    if (szBuf[uiScanIdx] == '\\' &&
                        uiScanIdx + 1 < uiCursor)
                    {
                        uiScanIdx += 2; /* skip escaped char */
                        continue;
                    }
                    if (szBuf[uiScanIdx] == ' ')
                    {
                        uiTokenStart  = uiScanIdx + 1;
                        bIsFirstToken = ST_FALSE;
                    }
                    uiScanIdx++;
                }

                uiCompletePrefixLen = uiCursor - uiTokenStart;

                memset(szPrefix, 0, sizeof(szPrefix));
                memcpy(szPrefix, szBuf + uiTokenStart,
                       uiCompletePrefixLen);

                if (bIsFirstToken == ST_TRUE)
                {
                    iCompleteCount = line_complete_cmd_query(
                        szPrefix, aaCompleteCands,
                        LINE_COMPLETE_MAX);
                }
                else
                {
                    iCompleteCount = line_complete_path_query(
                        szPrefix, g_line_ptCtx.szCwd,
                        aaCompleteCands, LINE_COMPLETE_MAX);
                }

                if (iCompleteCount <= 0)
                {
                    /* No candidates: ignore TAB silently */
                    iCompleteCur = -1;
                    line_redraw(szBuf, uiLen, uiCursor, NULL);
                    continue;
                }

                if (iCompleteCount == 1)
                {
                    /* Unique match: insert suffix immediately */
                    szFull     = aaCompleteCands[0];
                    szSuffix   = szFull + uiCompletePrefixLen;
                    uiSuffixLen = strlen(szSuffix);

                    if (uiLen + uiSuffixLen < ST_MAX_CMD - 1)
                    {
                        memmove(szBuf + uiCursor + uiSuffixLen,
                                szBuf + uiCursor,
                                uiLen - uiCursor + 1);
                        memcpy(szBuf + uiCursor,
                               szSuffix, uiSuffixLen);
                        uiLen    += uiSuffixLen;
                        uiCursor += uiSuffixLen;
                    }
                    iCompleteCur = -1;
                    szGhost[0]   = '\0';
                    line_redraw(szBuf, uiLen, uiCursor, NULL);
                    continue;
                }

                /* P23bis: insert longest common prefix before cycling */
                {
                    size_t uiCommonLen;
                    size_t uiLen0;
                    int    iCIdx;

                    uiLen0      = strlen(aaCompleteCands[0]);
                    uiCommonLen = uiLen0;

                    for (iCIdx = 1; iCIdx < iCompleteCount; iCIdx++)
                    {
                        size_t uiLenC;
                        size_t uiPos;

                        uiLenC = strlen(aaCompleteCands[iCIdx]);
                        if (uiLenC < uiCommonLen)
                        {
                            uiCommonLen = uiLenC;
                        }
                        for (uiPos = 0; uiPos < uiCommonLen; uiPos++)
                        {
                            if (aaCompleteCands[0][uiPos]
                            !=  aaCompleteCands[iCIdx][uiPos])
                            {
                                uiCommonLen = uiPos;
                                break;
                            }
                        }
                    }

                    if (uiCommonLen > uiCompletePrefixLen)
                    {
                        const char *szComSuffix;
                        size_t      uiSuffLen;

                        szComSuffix = aaCompleteCands[0]
                                     + uiCompletePrefixLen;
                        uiSuffLen   = uiCommonLen
                                     - uiCompletePrefixLen;

                        if (uiLen + uiSuffLen < ST_MAX_CMD - 1)
                        {
                            memmove(szBuf + uiCursor + uiSuffLen,
                                    szBuf + uiCursor,
                                    uiLen - uiCursor + 1);
                            memcpy(szBuf + uiCursor,
                                   szComSuffix, uiSuffLen);
                            uiLen    += uiSuffLen;
                            uiCursor += uiSuffLen;
                            /* Update prefix so ghost suffix is correct */
                            uiCompletePrefixLen = uiCommonLen;
                        }
                    }
                }

                /* Multiple candidates: enter completion mode */
                iCompleteCur = 0;
            }
            else
            {
                /* Cycle to next candidate */
                iCompleteCur =
                    (iCompleteCur + 1) % iCompleteCount;
            }

            /* Update ghost text for current candidate */
            szFull = aaCompleteCands[iCompleteCur];
            strncpy(szGhost, szFull + uiCompletePrefixLen,
                    sizeof(szGhost) - 1);
            szGhost[sizeof(szGhost) - 1] = '\0';

            line_redraw(szBuf, uiLen, uiCursor, szGhost);
            continue;
        }

        /* ---- History: UP (go older) ------------------------- */
        if (iKey == CON_KEY_UP)
        {
            iHistCount = line_history_count();
            if (iHistCount == 0)
            {
                continue;
            }

            if (iHistBrowse == -1)
            {
                /* Save current buffer before browsing */
                strncpy(szSavedInput, szBuf, ST_MAX_CMD - 1);
                szSavedInput[ST_MAX_CMD - 1] = '\0';
                iNewBrowse = iHistCount - 1;
            }
            else if (iHistBrowse > 0)
            {
                iNewBrowse = iHistBrowse - 1;
            }
            else
            {
                continue; /* already at oldest */
            }

            iHistBrowse = iNewBrowse;
            if (line_history_get(iHistBrowse, szBuf,
                                  ST_MAX_CMD) == ST_NO_ERROR)
            {
                uiLen    = strlen(szBuf);
                uiCursor = uiLen;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            continue;
        }

        /* ---- History: DOWN (go newer) ----------------------- */
        if (iKey == CON_KEY_DOWN)
        {
            if (iHistBrowse == -1)
            {
                continue; /* not browsing */
            }

            iHistCount = line_history_count();
            if (iHistBrowse < iHistCount - 1)
            {
                iHistBrowse++;
                if (line_history_get(iHistBrowse, szBuf,
                                      ST_MAX_CMD) == ST_NO_ERROR)
                {
                    uiLen    = strlen(szBuf);
                    uiCursor = uiLen;
                    line_redraw(szBuf, uiLen, uiCursor, NULL);
                }
            }
            else
            {
                /* Back to saved input */
                iHistBrowse = -1;
                strncpy(szBuf, szSavedInput, ST_MAX_CMD - 1);
                szBuf[ST_MAX_CMD - 1] = '\0';
                uiLen    = strlen(szBuf);
                uiCursor = uiLen;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            continue;
        }

        /* ---- Cursor movement -------------------------------- */
        if (iKey == CON_KEY_LEFT)
        {
            if (uiCursor > 0)
            {
                uiCursor--;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            continue;
        }
        if (iKey == CON_KEY_RIGHT)
        {
            if (uiCursor < uiLen)
            {
                uiCursor++;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            continue;
        }
        if (iKey == CON_KEY_HOME)
        {
            uiCursor = 0;
            line_redraw(szBuf, uiLen, uiCursor, NULL);
            continue;
        }
        if (iKey == CON_KEY_END)
        {
            uiCursor = uiLen;
            line_redraw(szBuf, uiLen, uiCursor, NULL);
            continue;
        }

        /* ---- Deletion --------------------------------------- */
        if (iKey == CON_KEY_BACKSPACE)
        {
            if (uiCursor > 0)
            {
                memmove(szBuf + uiCursor - 1,
                        szBuf + uiCursor,
                        uiLen - uiCursor + 1);
                uiCursor--;
                uiLen--;
                iHistBrowse = -1;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            continue;
        }
        if (iKey == CON_KEY_DELETE)
        {
            if (uiCursor < uiLen)
            {
                memmove(szBuf + uiCursor,
                        szBuf + uiCursor + 1,
                        uiLen - uiCursor);
                uiLen--;
                szBuf[uiLen] = '\0';
                iHistBrowse  = -1;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            continue;
        }

        /* ---- Printable character: insert at cursor ---------- */
        if (iKey >= 0x20 && iKey <= 0x7E)
        {
            if (uiLen < ST_MAX_CMD - 1)
            {
                if (uiCursor < uiLen)
                {
                    memmove(szBuf + uiCursor + 1,
                            szBuf + uiCursor,
                            uiLen - uiCursor + 1);
                }
                szBuf[uiCursor] = (char)iKey;
                uiCursor++;
                uiLen++;
                szBuf[uiLen] = '\0';
                iHistBrowse  = -1;
                line_redraw(szBuf, uiLen, uiCursor, NULL);
            }
            continue;
        }

        /* All other keys: ignore silently */
    }
}

/* ------------------------------------------------------------------
 * Script (batch) mode
 * ------------------------------------------------------------------ */
static st_error_t line_exec_script_line(char* szInput)
{
	size_t        uiLen;
	st_error_t    eResult;
    parsed_cmd_t  tParsed;
    
	/* -- [LINE]52. Strip trailing CR/LF -- */
	uiLen = strlen(szInput);
	while (uiLen > 0
		   && (szInput[uiLen - 1] == '\n'
		   ||  szInput[uiLen - 1] == '\r'))
	{
		szInput[--uiLen] = '\0';
	}

	/* -- [LINE]53. Skip comment lines and blank lines -- */
	if (szInput[0] == '#' || uiLen == 0)
	{
		return ST_NO_ERROR;
	}

	/* -- [LINE]54. Parse then dispatch; a parse failure is reported as ST_ERROR -- */
	eResult = line_parse_cmd(szInput, &tParsed);

	if (eResult == ST_NO_ERROR)
	{
		return line_dispatch(&tParsed);
	}
	else
	{
		return ST_ERROR;
	}
}

static st_error_t line_exec_script(const char     *szPath)
{
    char          szInput[ST_MAX_CMD];
    st_error_t    eResult;
    

    LOG_TRACE("szPath='%s'", szPath ? szPath : "NULL");

    /* -- [LINE]55. Reject a NULL/empty script path -- */
    if (szPath == NULL || szPath[0] == '\0')
    {
        LOG_ERROR("NULL/empty parameter");
        return ST_ERROR;
    }

    /* -- [LINE]56. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

	/* -- [LINE]57. Open the script file on first call; fopen failure -> ST_ERROR -- */
	if (!g_line_ptCtx.pfScript && g_line_ptCtx.iScriptLine == 0)
	{
		g_line_ptCtx.pfScript = fopen(szPath, "r");
		if (g_line_ptCtx.pfScript == NULL)
		{
			LOG_ERROR("cannot open script '%s': %s",
					szPath, strerror(errno));
			return ST_ERROR;
		}
    }

    LOG_INFO("running script '%s'", szPath);

    /* -- [LINE]58. Full-run mode: dispatch every line until EOF or quit -- */
    if (!g_line_ptCtx.bDebugSteps)
	{
		/* Execute full script in one run */
		LOG_INFO("script '%s' full run mode from line %d", 
				  szPath, g_line_ptCtx.iScriptLine);
		
		while (g_line_ptCtx.bRunning == ST_TRUE
			   && fgets(szInput, sizeof(szInput), g_line_ptCtx.pfScript) != NULL)
		{
			eResult = line_exec_script_line(szInput);
			if (eResult == ST_ERROR)
				continue;
		}
		
		fclose(g_line_ptCtx.pfScript);
		g_line_ptCtx.pfScript = NULL;
		
		if (eResult == ST_ERROR)
		{
			LOG_INFO("script '%s' aborted on error", szPath);
		}
		else
		{
			LOG_INFO("script '%s' complete", szPath);
		}
		
		return eResult;
	}
	else
	{
		/* -- [LINE]59. Debug-step mode: dispatch exactly one line per call -- */
		if (g_line_ptCtx.bRunning == ST_TRUE
			   && fgets(szInput, sizeof(szInput), g_line_ptCtx.pfScript) != NULL)
		{
			LOG_INFO("script '%s' debug mode on line %d", szPath, g_line_ptCtx.iScriptLine);
			eResult = line_exec_script_line(szInput);
			g_line_ptCtx.iScriptLine++;
			return eResult;
		}
		else
		{
			/* -- [LINE]60. EOF in debug-step mode: close, reset, auto-disable bDebugSteps -- */
			fclose(g_line_ptCtx.pfScript);
			g_line_ptCtx.pfScript = NULL;
			g_line_ptCtx.bDebugSteps = ST_FALSE;
			g_line_ptCtx.iScriptLine = 0;
			LOG_INFO("script '%s' complete (debug mode)", szPath);
			return ST_NO_ERROR;
		}
	}
}

static st_error_t line_cmd_script(const parsed_cmd_t *ptParsed)
{
    char szPath[ST_MAX_PATH];

    LOG_TRACE("ptParsed=%p", (void *)ptParsed);

    /* -- [LINE]61. Reject a NULL parsed command -- */
    if (ptParsed == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]62. Do not execute if line is not initialized -- */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- [LINE]63. Missing filename argument: warn, do not abort the caller -- */
    if (ptParsed->iArgc < 2)
    {
        line_print_warning("script: usage: script <file>");
        return ST_NO_ERROR;
    }

    /* -- [LINE]64. Run the nested script; a failure is reported, never propagated -- */
    strncpy(szPath, ptParsed->aszArgv[1], ST_MAX_PATH - 1);
    szPath[ST_MAX_PATH - 1] = '\0';

    if (line_exec_script(szPath) != ST_NO_ERROR)
        line_print_error("script: failed to run '%s'.", szPath);

    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public API — lifecycle
 * ------------------------------------------------------------------ */

st_u64_t line_init(const char* szScriptFile)
{
    char       *pCwd;
    st_error_t  eResult;

    LOG_TRACE("Init console line context -- szScriptFile=%p", szScriptFile);

    /* -- [LINE]1. Reject any NULL incoming parameter -- */
    if (szScriptFile == NULL)
    {
        LOG_ERROR("NULL parameter");
        return ST_ERROR;
    }

    /* -- [LINE]2. Log Information if already initialised -- */
    if (g_line_ptCtx.bRunning == ST_TRUE)
    {
        LOG_INFO("Already initialised");
        return (st_u64_t)&g_line_ptCtx;
    }
    
    g_line_ptCtx.bRunning = ST_TRUE;

    /* P24: auto-detect ANSI capability based on stdout TTY status */
    /* -- [LINE]3. Auto-detect ANSI capability -- */
#ifdef ST_PLATFORM_WINDOWS
    g_line_ptCtx.bColors = _isatty(_fileno(stdout)) ? ST_TRUE : ST_FALSE;
#else
    g_line_ptCtx.bColors = isatty(STDOUT_FILENO) ? ST_TRUE : ST_FALSE;
#endif

    /* -- [LINE]4. get current working directory -- */
    pCwd = getcwd(g_line_ptCtx.szCwd, ST_MAX_PATH);
    if (pCwd == NULL)
    {
        LOG_ERROR("getcwd() failed - using '.'");
        strncpy(g_line_ptCtx.szCwd, ".", ST_MAX_PATH - 1);
        g_line_ptCtx.szCwd[ST_MAX_PATH - 1] = '\0';
    }

    /* -- [LINE]5. Fills context structure fields (mutex, script) -- */
    /* Create the mutex protecting szSelected */
    eResult = platform_mutex_create(&g_line_ptCtx.ptSelectedMutex);
    if (eResult != ST_NO_ERROR)
    {
        LOG_ERROR("platform_mutex_create failed for ptSelectedMutex");
        return ST_ERROR;
    }

    /* Check if any script in given in parameter */
    if (szScriptFile[0] != '\0')
    {
        strncpy(g_line_ptCtx.szScriptFile, szScriptFile,
                ST_MAX_PATH - 1);
        g_line_ptCtx.szScriptFile[ST_MAX_PATH - 1] = '\0';
		g_line_ptCtx.iScriptLine = 0;
		g_line_ptCtx.bDebugSteps = ST_FALSE;
		g_line_ptCtx.pfScript    = NULL;
    }

    /* -- [LINE]6. Load console commands history -- */
    /* Reset count before load: -1 is the uninitialised sentinel; 0 means
     * "no entries yet" and is the correct baseline for line_hist_add(). */
    line_history_load(NULL);

    LOG_INFO("console initialised, cwd='%s'", g_line_ptCtx.szCwd);
    return (st_u64_t)&g_line_ptCtx;
}

st_error_t line_run()
{
    char         szInput[ST_MAX_CMD];
    parsed_cmd_t tParsed;
    st_error_t   eResult;
    st_bool_t    bRawMode;
    size_t       uiLen;

    LOG_TRACE("Running the console command line");

    /* -- 1. Check if console line is initialized - return if not */
    if (!g_line_ptCtx.bRunning)
    {
        LOG_ERROR("Use line_init() before use of any line_*() function");
        return ST_ERROR;
    }

    /* -- Batch / script mode ----------------------------------- */
    if (g_line_ptCtx.szScriptFile[0] != '\0')
    {
        return line_exec_script(g_line_ptCtx.szScriptFile);
    }

    /* -- Banner ------------------------------------------------ */
    printf("\n");
    printf("%s%s"
           "  +-----------------------------------------+\n"
           "  |  %-40s|\n"
           "  |  %-40s|\n"
           "  |  %-40s|\n"
           "  +-----------------------------------------+\n"
           "%s\n",
           c_bold(), c_cyan(),
           ST_APP_NAME " " ST_APP_VERSION,
           ST_APP_DESC,
           "Type 'help' for available commands.",
           c_reset());

    LOG_INFO("console loop starting");

    /* P8: set initial console title */
    line_update_console_title();

    /* -- Switch to raw mode for the rich line editor ----------- */
    bRawMode = ST_FALSE;
    eResult  = console_set_raw();
    if (eResult == ST_NO_ERROR)
    {
        bRawMode = ST_TRUE;
    }
    else
    {
        LOG_INFO("stdin not a TTY - using plain fgets() input");
    }

    /* -- Main loop --------------------------------------------- */
    while (g_line_ptCtx.bRunning == ST_TRUE)
    {
        if (bRawMode == ST_TRUE)
        {
            eResult = line_read_rich(szInput);
            if (eResult != ST_NO_ERROR)
            {
                LOG_INFO("stdin EOF - requesting shutdown");
                g_line_ptCtx.bRunning = ST_FALSE;
                break;
            }
        }
        else
        {
            /* Plain fallback (non-TTY: CI, piped input) */
            printf(ST_APP_NAME "> ");
            fflush(stdout);

            if (fgets(szInput, sizeof(szInput), stdin) == NULL)
            {
                printf("\n");
                LOG_INFO("stdin EOF - requesting shutdown");
                g_line_ptCtx.bRunning = ST_FALSE;
                break;
            }

            uiLen = strlen(szInput);
            if (uiLen > 0 && szInput[uiLen - 1] == '\n')
            {
                szInput[--uiLen] = '\0';
            }
            if (uiLen > 0 && szInput[uiLen - 1] == '\r')
            {
                szInput[--uiLen] = '\0';
            }
        }

        eResult = line_parse_cmd(szInput, &tParsed);
        if (eResult != ST_NO_ERROR)
        {
            LOG_ERROR("line_parse_cmd failed for input '%s'", szInput);
            continue;
        }

        eResult = line_dispatch(&tParsed);
        if (eResult != ST_NO_ERROR)
        {
            LOG_ERROR("line_dispatch returned error for '%s'", szInput);
            /* Non-fatal: log and continue */
        }

        /* P8: refresh console title after each command (state may change) */
        line_update_console_title();
    }

    /* -- Restore terminal mode --------------------------------- */
    if (bRawMode == ST_TRUE)
    {
        eResult = console_restore();
        if (eResult != ST_NO_ERROR)
        {
            LOG_ERROR("console_restore() failed");
        }
    }

    LOG_INFO("console loop exited");
    return ST_NO_ERROR;
}

st_error_t line_shutdown()
{
    LOG_TRACE("Shutdown requested");

    /* Close any open dir view */
    if (g_line_ptCtx.ptDirView != NULL)
    {
        st_u64_t eResult = dir_close(&g_line_ptCtx.ptDirView);
        if (eResult == ST_ERROR)
        {
            LOG_ERROR("dir: could not close previous view");
        }
        g_line_ptCtx.ptDirView = NULL;
        g_line_ptCtx.ptDirCtx = (dir_context_t*)eResult;
    }

    /* Close any open text edit view */
    if (g_line_ptCtx.ptEditTxtView != NULL)
    {
        edit_txt_close(&g_line_ptCtx.ptEditTxtView);
        g_line_ptCtx.ptEditTxtView = NULL;
    }

    /* Close any open hex edit view */
    if (g_line_ptCtx.ptEditHexView != NULL)
    {
        edit_hex_close(&g_line_ptCtx.ptEditHexView);
        g_line_ptCtx.ptEditHexView = NULL;
    }

    /* Close any open mount view */
    if (g_line_ptCtx.ptMountView != NULL)
    {
        mount_view_close(&g_line_ptCtx.ptMountView);
        g_line_ptCtx.ptMountView = NULL;
    }

    /* Close any open execution session */
    if (exec_is_open())
    {
        exec_close();
    }

    /* Save history */
    line_history_save(NULL);

    /* Destroy the selected-path mutex */
    if (g_line_ptCtx.ptSelectedMutex != NULL)
    {
        platform_mutex_destroy(&g_line_ptCtx.ptSelectedMutex);
        g_line_ptCtx.ptSelectedMutex = NULL;
    }

    memset(&g_line_ptCtx, 0, sizeof(line_context_t));
    g_line_ptCtx.ulMagic  = OBJ_MAGIC;
    g_line_ptCtx.eObject  = ST_LINE_CTX;
    LOG_INFO("console shutdown complete");
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Public API — console output
 * ------------------------------------------------------------------ */

void line_print_msg(const char *szFmt, ...)
{
    if (szFmt == NULL)
    {
        return;
    }

    if (!(g_line_ptCtx.bQuiet))
    {
        va_list vaArgs;

        printf("  ");
        va_start(vaArgs, szFmt);
        vprintf(szFmt, vaArgs);
        va_end(vaArgs);
        printf("\n");
    }
    else
    {
        /* Log the information message into the log file */
        va_list vaArgs;
        char buf[ST_MAX_MSG];

        va_start(vaArgs, szFmt);
        vsnprintf(buf, ST_MAX_MSG, szFmt, vaArgs);
        va_end(vaArgs);
        
        LOG_INFO(buf);
    }
}

void line_print_warning(const char *szFmt, ...)
{
    if (szFmt == NULL)
    {
        return;
    }

    if (!(g_line_ptCtx.bQuiet))
    {
        va_list vaArgs;

        printf("%s  Warning: ", c_yellow());
        va_start(vaArgs, szFmt);
        vprintf(szFmt, vaArgs);
        va_end(vaArgs);
        printf("%s\n", c_reset());
    }
    else
    {
        /* Log the warning message into the log file (as an error) */
        LOG_TODO("Log a console warning in a specific [WARN] category for test purpose");
        va_list vaArgs;
        char buf[ST_MAX_MSG];

        va_start(vaArgs, szFmt);
        vsnprintf(buf, ST_MAX_MSG, szFmt, vaArgs);
        va_end(vaArgs);
        
        LOG_ERROR(buf);
    }
}

void line_print_error(const char *szFmt, ...)
{
    if (szFmt == NULL)
    {
        return;
    }

    if (!(g_line_ptCtx.bQuiet))
    {
        va_list vaArgs;

        printf("%s  Error: ", c_red());
        va_start(vaArgs, szFmt);
        vprintf(szFmt, vaArgs);
        va_end(vaArgs);
        printf("%s\n", c_reset());
    }
    else
    {
        /* Log the error message into the log file */
        va_list vaArgs;
        char buf[ST_MAX_MSG];

        va_start(vaArgs, szFmt);
        vsnprintf(buf, ST_MAX_MSG, szFmt, vaArgs);
        va_end(vaArgs);
        
        LOG_ERROR(buf);
    }
}

char* line_get_current_dir()
{
    return g_line_ptCtx.szCwd;
}

void line_enable_script_debug() {g_line_ptCtx.bDebugSteps = ST_TRUE;}
void line_disable_script_debug() {g_line_ptCtx.bDebugSteps = ST_FALSE;}
