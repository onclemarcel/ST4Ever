/*
 * line.h - ST4Ever console line reader and command dispatcher
 *
 * Manages the interactive console loop: displays the prompt,
 * reads user input, parses the command and its arguments,
 * and dispatches to the appropriate command handler.
 *
 * Command syntax:
 *   <command> [arg1 [arg2 ...]]
 *   ^-- first word only, matched against the command table.
 *              ^-- tab-completed against files/dirs (UC4.3).
 *
 * Rich line editor (UC4.2/UC4.3):
 *   - cursor      : LEFT/RIGHT/Home/End
 *   - deletion    : Backspace/Delete
 *   - history     : UP/DOWN circular ring, persisted in
 *                   ~/.st4ever_history between sessions
 *   - completion  : TAB cycles commands (1st word) or paths
 *   - ghost text  : dim completion suffix shown at cursor
 *   - prompt      : contextual — shows trace and selection state
 *   - colors      : ANSI output toggled by `colors on/off`
 *   - script      : non-interactive batch mode via --script file
 *
 * CTRL conflict notes (UC4.3 / UC24E):
 *   CTRL+I = 0x09 = TAB — TAB always drives tab-completion;
 *     CMD_IMAGE is accessible only via "i" / "image".
 *   CTRL+M = 0x0D = CR  — CR always drives ENTER/commit;
 *     CMD_MOUNT also via CTRL+O (0x0F, UC24E P52).
 *   CTRL+U removed (UC24E P55 — umount command deleted).
 */

#ifndef LINE_H
#define LINE_H

#include "common.h"
#include "dir.h"
#include "mount.h"
#include "edit_txt.h"
#include "edit_hex.h"

/* ------------------------------------------------------------------
 * Command identifiers
 * ------------------------------------------------------------------ */

typedef enum cmd_id_s
{
    CMD_UNKNOWN  = -1,  /* Unrecognised command token                */
    CMD_NONE     =  0,  /* Empty input line                          */
    CMD_HELP,           /* h | help    | CTRL+H                      */
    CMD_QUIT,           /* q | quit    | CTRL+Q / CTRL+C             */
    CMD_DIR,            /* d | dir     | CTRL+D                      */
    CMD_LOAD,           /* l | load    | CTRL+L                      */
    CMD_EDIT,           /* e | edit    | CTRL+E                      */
    CMD_IMAGE,          /* i | image   (no CTRL+I — TAB reserved)    */
    CMD_MOUNT,          /* m | mount   (no CTRL+M — ENTER reserved)  */
                        /*   also CTRL+O (UC24E P52)                 */
    CMD_WHERE,          /* w | where   | CTRL+W                      */
    CMD_TRACE,          /* t | trace   | CTRL+T                      */
    CMD_EXECUTE,        /* x | execute | CTRL+X                      */
    CMD_COLORS,         /* c | colors  on|off (toggle ANSI output)   */
    CMD_INFO,           /* n | info      (application dashboard)     */
    CMD_HISTORY,        /* y | history [N]                           */
    CMD_ST2MSA,         /* s | st2msa  [--dir p] [--all] [-r]        */
    CMD_MSA2ST,         /* a | msa2st  [--dir p] [--all] [-r]        */
    CMD_SCRIPT,         /* r | script  <file>                        */
    CMD_COUNT           /* Sentinel - must be last                   */
} cmd_id_t;

/* ------------------------------------------------------------------
 * Parsed command
 * ------------------------------------------------------------------ */

#define LINE_MAX_ARGS     8    /* Maximum arguments per command        */
#define LINE_HISTORY_MAX  64   /* Maximum history ring entries         */
#define LINE_COMPLETE_MAX 32   /* Maximum completion candidates        */

typedef struct parsed_cmd_s
{
    cmd_id_t  eCmd;                     /* Matched command identifier */
    char      szRaw[ST_MAX_CMD];        /* Verbatim input line        */
    int       iArgc;                    /* Token count (argv[0]=cmd)  */
    char     *aszArgv[LINE_MAX_ARGS];   /* Pointers into szArgBuf     */
    char      szArgBuf[ST_MAX_CMD];     /* Tokenisation working copy  */
} parsed_cmd_t;

/* ------------------------------------------------------------------
 * Console context
 * ------------------------------------------------------------------ */
typedef struct line_context_s
{
    st_u32_t    ulMagic;                   /* Magic ST4Ever OO-like tag */
    st_object_t eObject;                   /* Object type for tests     */
    
    char        szCwd[ST_MAX_PATH];        /* Current working dir       */
    char        szSelected[ST_MAX_PATH];   /* Path selected via `dir`   */
    st_mutex_t *ptSelectedMutex;           /* Protects szSelected       */
    st_bool_t   bColors;                   /* Console shows ANSI colors */
    st_bool_t   bRunning;                  /* ST_FALSE = shutdown       */

    dir_view_t      *ptDirView;           /* Pointer to the dir view    */
    dir_context_t   *ptDirCtx;            /* Pointer to the dir context */
    edit_txt_view_t *ptEditTxtView;       /* Pointer to the text view   */
    edit_hex_view_t *ptEditHexView;       /* Pointer to the hex view    */
    mount_view_t    *ptMountView;         /* Pointer to the monut view  */

    char aHistory[LINE_HISTORY_MAX][ST_MAX_CMD];
    int  iHistCount;   /* valid entries, 0..LINE_HISTORY_MAX */
    int  iHistHead;    /* next write slot                    */

    char        szScriptFile[ST_MAX_PATH]; /* --script path (UC4.3)     */
    st_bool_t   bDebugSteps;               /* line by line script mode  */
    FILE       *pfScript;                  /* Script file pointer       */
    int         iScriptLine;               /* Current script line read  */

    // Test-related values
    st_bool_t   bQuiet;   /* Quiet mode requested by use_case_*.c tests */

} line_context_t;

/* ------------------------------------------------------------------
 * API — lifecycle
 * ------------------------------------------------------------------ */

/*
 * line_init() - Initialise the console subsystem.
 *
 * Clears the context, captures cwd, creates ptSelectedMutex, and
 * loads ~/.st4ever_history.
 *
 * Parameters:
 *   szScriptFile [in] : file name of a script to execute
 *
 * Returns:
 *   Value of the global line_context_t structure pointer on success.
 *   ST_ERROR    if getcwd() fails.
 */
st_u64_t line_init(const char* szScriptFile);

/*
 * line_run() - Start the blocking interactive console loop.
 *
 * If g_line_ptCtx.szScriptFile is non-empty, reads commands from that file
 * and returns when exhausted (batch mode, non-interactive).
 * Otherwise enters the interactive raw-mode loop; returns on `quit`,
 * EOF, or fatal error.
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   ST_NO_ERROR on normal exit.
 *   ST_ERROR    on fatal internal error.
 */
st_error_t line_run();

/*
 * line_shutdown() - Release console resources.
 *
 * Saves ~/.st4ever_history, closes any open dir view, destroys the
 * ptSelectedMutex, and zeroes the context.
 *
 * Parameters:
 *   None
 *
 * Returns:
 *   ST_NO_ERROR always.
 */
st_error_t line_shutdown();

/* ------------------------------------------------------------------
 * API — console output
 * ------------------------------------------------------------------ */

void line_print_msg(const char *szFmt, ...);
void line_print_warning(const char *szFmt, ...);
void line_print_error(const char *szFmt, ...);

/* ------------------------------------------------------------------
 * API — selected path accessor (thread-safe)
 * ------------------------------------------------------------------ */

/*
 * line_set_selected() - Update szSelected under mutex.
 *
 * Called from the dir-view window thread.  NULL szPath clears the
 * selection.
 *
 * Parameters:
 *   szPath [in]     : Absolute path to record (NULL = clear).
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    on error
 */
st_error_t line_set_selected(const char     *szPath);

/*
 * line_get_selected() - Read szSelected under mutex.
 *
 * Parameters:
 *   szBuf  [out] : Receives selected path (empty string if none).
 *   uiLen  [in]  : Buffer size (>= 1).
 *
 * Returns:
 *   ST_NO_ERROR on success.
 *   ST_ERROR    if szBuf is NULL, or uiLen == 0.
 */
st_error_t line_get_selected(char                 *szBuf,
                               size_t                uiLen);

/* ------------------------------------------------------------------
 * Command history, tab-completion query and colour toggle (2026-07-25:
 * made static in line.c - line_history_add/count/get/save/load and
 * line_complete_cmd_query/path_query have no caller outside line.c
 * (line_read_rich()'s raw-terminal loop, line_cmd_history(), line_init()/
 * line_shutdown()); line_history_clear() had no caller at all and was
 * removed outright. Being declared in this .h had accidentally biased
 * use_case_05.c's test design toward direct API calls instead of the
 * grey-box `line_run()`/`line_enable_script_debug()` dispatch path or
 * white-box field access on `line_context_t` (`iHistCount`, `iHistHead`,
 * `aHistory[][]`, `bColors`) - see use_case_05.c and the
 * [[test-tagging-campaign]] memory for the full rationale per function.
 * A synthetic-keystroke injection technique for line_read_rich() itself
 * (to close the remaining gap black-box) is proposed but not
 * implemented - see CLAUDE.md §7 Pxx.
 * ------------------------------------------------------------------ */

/* ------------------------------------------------------------------
 * API — console title
 * ------------------------------------------------------------------ */

/*
 * line_update_console_title() - Refresh the terminal window title.
 *
 * Format: "ST4Ever vX.Y.Z | <cwd> [| sel: <file>] [| T]"
 * On Windows: SetConsoleTitleA(); on Linux: ANSI OSC 0 escape.
 *
 * Parameters:
 *   None
 */
st_error_t line_update_console_title();

char* line_get_current_dir();

void line_enable_script_debug(); 
void line_disable_script_debug();

#endif /* LINE_H */
