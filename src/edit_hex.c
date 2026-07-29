/*
 * edit_hex.c - Hex + ASCII + disassembly editor view
 *
 * UC9:  Data model (flat heap buffer, replace-mode), hex+ASCII rendering,
 *       full navigation, TAB to switch zones, CTRL+S save.
 * UC10: Disassembly panel on the right side of the window, synchronized
 *       bidirectionally with the hex cursor.  Cache of CACHE_LINES
 *       instructions around the cursor is rebuilt on each cursor move.
 *       TAB now cycles HEX → ASCII → DISASM → HEX.  F2 toggles panel.
 * UC24C: Info band at the bottom (2 rows): sector type + BPB layout on
 *       row 1, editable annotation note on row 2.  JSON annotation file
 *       (<basename>.json) loaded/saved alongside the image.  CTRL+N
 *       activates note editing; CTRL+S saves both hex file and JSON.
 * UC24D: Band row 1 BPB labels (FAT1/FAT2/Root/Data) and JSON labeled-
 *       sector chips are rendered in link colour and clickable; clicking
 *       jumps the hex cursor to that sector.  edit_hex_set_cursor_pos()
 *       added as public API.
 */

#include "edit_hex.h"
#include "file.h"
#include "trace.h"
#include "gui.h"
#include "renderer.h"
#include "disassemble.h"
#include "sector_analyze.h"
#include "image_annot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ------------------------------------------------------------------
 * Colours — hex+ASCII panel
 * ------------------------------------------------------------------ */

static const renderer_color_t g_clrBg      = { 0.06f, 0.06f, 0.08f, 1.0f };
static const renderer_color_t g_clrAddrBg  = { 0.09f, 0.09f, 0.13f, 1.0f };
static const renderer_color_t g_clrCurRow  = { 0.10f, 0.10f, 0.16f, 1.0f };
static const renderer_color_t g_clrAddr    = { 0.50f, 0.50f, 0.65f, 1.0f };
static const renderer_color_t g_clrHex     = RENDERER_COLOR_LTGRAY;
static const renderer_color_t g_clrAscii   = { 0.55f, 0.85f, 0.55f, 1.0f };
static const renderer_color_t g_clrDot     = { 0.28f, 0.28f, 0.32f, 1.0f };
static const renderer_color_t g_clrSep     = { 0.22f, 0.22f, 0.30f, 1.0f };
static const renderer_color_t g_clrCurHex  = { 0.20f, 0.40f, 0.90f, 1.0f };
static const renderer_color_t g_clrCurAsc  = { 0.80f, 0.65f, 0.10f, 1.0f };
static const renderer_color_t g_clrCurTxt  = RENDERER_COLOR_WHITE;

/* ------------------------------------------------------------------
 * Colours — disassembly panel (UC10)
 * ------------------------------------------------------------------ */

/* Valid 68000 instruction (will be non-DC.W after UC11-14)             */
static const renderer_color_t g_clrDisasm      = { 0.85f, 0.75f, 0.50f, 1.0f };
/* DC.W fallback (stub, dim)                                            */
static const renderer_color_t g_clrDisasmDC    = { 0.45f, 0.40f, 0.30f, 1.0f };
/* Highlighted instruction when cursor is in DISASM zone                */
static const renderer_color_t g_clrDisasmHL    = { 0.15f, 0.30f, 0.55f, 1.0f };
/* Panel separator background                                           */
static const renderer_color_t g_clrDisasmSepBg = { 0.09f, 0.09f, 0.13f, 1.0f };

/* ------------------------------------------------------------------
 * Colours — sector type tints (UC24B)
 * One entry per sector_type_t value [0..SECTOR_TYPE_COUNT-1].
 * Subtle dark hues overlaid on rows belonging to a classified sector.
 * SECTOR_UNKNOWN keeps the default background (no rect drawn).
 * ------------------------------------------------------------------ */

static const renderer_color_t g_aSecTint[SECTOR_TYPE_COUNT] = {
    { 0.06f, 0.06f, 0.08f, 1.0f }, /* UNKNOWN          - default bg   */
    { 0.14f, 0.06f, 0.24f, 1.0f }, /* BOOT_NOBOOT      - violet       */
    { 0.20f, 0.08f, 0.32f, 1.0f }, /* BOOT_BOOT        - vivid violet */
    { 0.05f, 0.08f, 0.26f, 1.0f }, /* FAT12            - blue         */
    { 0.05f, 0.18f, 0.20f, 1.0f }, /* DIRECTORY        - teal         */
    { 0.06f, 0.13f, 0.15f, 1.0f }, /* DIRECTORY_DELETED- muted teal   */
    { 0.05f, 0.20f, 0.07f, 1.0f }, /* CODE_DEMO        - green        */
    { 0.05f, 0.16f, 0.05f, 1.0f }, /* CODE_GEMDOS      - softer green */
    { 0.18f, 0.13f, 0.03f, 1.0f }, /* CODE_PACKER      - amber        */
    { 0.14f, 0.14f, 0.05f, 1.0f }, /* DATA_SINUS       - yellow       */
    { 0.14f, 0.11f, 0.09f, 1.0f }, /* DATA_ASCII       - warm gray    */
    { 0.10f, 0.10f, 0.16f, 1.0f }, /* DATA_BINARY      - cool blue-gray*/
    { 0.18f, 0.10f, 0.03f, 1.0f }, /* DATA_PACKED      - orange       */
    { 0.04f, 0.04f, 0.05f, 1.0f }, /* BSS_ZERO         - near-black   */
    { 0.24f, 0.05f, 0.05f, 1.0f }, /* UNFORMATTED      - dark red     */
    { 0.24f, 0.11f, 0.03f, 1.0f }, /* PROTECTION       - dark rust    */
};

/* ------------------------------------------------------------------
 * Colours — info band (UC24C)
 * ------------------------------------------------------------------ */

static const renderer_color_t g_clrBandBg   = { 0.08f, 0.08f, 0.12f,
                                                  1.0f };
static const renderer_color_t g_clrBandText = { 0.78f, 0.78f, 0.90f,
                                                  1.0f };
static const renderer_color_t g_clrBandNote = { 0.55f, 0.75f, 0.55f,
                                                  1.0f };
static const renderer_color_t g_clrBandNoteActive = { 0.90f, 0.90f,
                                                        0.40f, 1.0f };
/* Clickable navigation label colour (UC24D) */
static const renderer_color_t g_clrBandLink = { 0.40f, 0.88f, 0.95f,
                                                  1.0f };

/* ------------------------------------------------------------------
 * Hex nibble lookup
 * ------------------------------------------------------------------ */

static const char g_szNib[] = "0123456789ABCDEF";

/* ------------------------------------------------------------------
 * Forward declarations
 * ------------------------------------------------------------------ */

static st_error_t ehex_load(edit_hex_view_t *ptV, const char *szPath);
static void       ehex_classify_sectors(edit_hex_view_t *ptV);
static void       ehex_jump_to_lba(edit_hex_view_t *ptV, int iLba);
static st_error_t ehex_save(edit_hex_view_t *ptV);
static void       ehex_update_title(edit_hex_view_t *ptV);
static void       ehex_recalc_layout(edit_hex_view_t *ptV);
static int        ehex_row_count(const edit_hex_view_t *ptV);
static int        ehex_hex_area_h(const edit_hex_view_t *ptV);
static void       ehex_scroll_to_cursor(edit_hex_view_t *ptV);
static void       ehex_build_hex_row(const edit_hex_view_t *ptV,
                                      int iRow, char *szOut);
static void       ehex_build_asc_row(const edit_hex_view_t *ptV,
                                      int iRow, char *szOut);
static void       ehex_band_sync(edit_hex_view_t *ptV);
static void       ehex_render_band(edit_hex_view_t *ptV);
static void       ehex_render(edit_hex_view_t *ptV);
static void       ehex_handle_key(edit_hex_view_t *ptV,
                                   gui_key_t eKey, char cChar,
                                   st_u8_t uiMods);
static void       ehex_handle_click(edit_hex_view_t *ptV,
                                     int iX, int iY);
static void       ehex_event_callback(gui_window_t hWnd,
                                       gui_event_t *ptEvent,
                                       void        *pCtx);

/* Disassembly helpers (UC10) */
static void       ehex_disasm_cache_update(edit_hex_view_t *ptV);
static void       ehex_disasm_find_cursor(edit_hex_view_t *ptV);
static void       ehex_disasm_scroll_to_cursor(edit_hex_view_t *ptV);
static void       ehex_disasm_render(edit_hex_view_t *ptV);

/* ------------------------------------------------------------------
 * File I/O
 * ------------------------------------------------------------------ */

/*
 * ehex_load() - validate szPath and load its full contents into ptV.
 *
 * Parameters:
 *   ptV    [IN/OUT] : view whose pData/uiSize are filled with the
 *                      loaded file contents
 *   szPath [IN]     : path of the file to load
 *
 * Returns:
 *   ST_NO_ERROR : file validated (exists, not a dir, within
 *                 EDIT_HEX_MAX_SIZE) and fully read into ptV->pData
 *   ST_ERROR    : file_stat()/file_open()/file_read() failure, path
 *                 missing, path is a directory, or file too large
 *
 * This helper is currently called by:
 * - edit_hex_open() - run when opening a file in the hex view
 *
 */
static st_error_t ehex_load(edit_hex_view_t *ptV, const char *szPath)
{
    file_stat_t tStat;
    file_t     *ptFile = NULL;
    st_u8_t    *pBuf   = NULL;
    size_t      uiRead = 0;

    memset(&tStat, 0, sizeof(tStat));
    /* -- [EDIT_HEX]1. file_stat() call failure guard -- */
    if (file_stat(szPath, &tStat) != ST_NO_ERROR)
    {
        LOG_ERROR("file_stat failed for '%s'", szPath);
        return ST_ERROR;
    }
    /* -- [EDIT_HEX]2. path does not exist guard -- */
    if (!tStat.bExists)
    {
        LOG_ERROR("file not found: '%s'", szPath);
        return ST_ERROR;
    }
    /* -- [EDIT_HEX]3. path is a directory guard -- */
    if (tStat.bIsDir)
    {
        LOG_ERROR("'%s' is a directory", szPath);
        return ST_ERROR;
    }
    /* -- [EDIT_HEX]4. file exceeds EDIT_HEX_MAX_SIZE guard -- */
    if (tStat.uiSize > EDIT_HEX_MAX_SIZE)
    {
        LOG_ERROR("file too large (%llu bytes, max %u)",
                  (unsigned long long)tStat.uiSize,
                  (unsigned)EDIT_HEX_MAX_SIZE);
        return ST_ERROR;
    }

    /* Allocate buffer; always at least 1 byte so pData != NULL        */
    /* -- [EDIT_HEX]5. malloc() failure guard -- */
    pBuf = (st_u8_t *)malloc(tStat.uiSize > 0
                              ? (size_t)tStat.uiSize : 1u);
    if (pBuf == NULL)
    {
        LOG_ERROR("malloc failed for %llu bytes",
                  (unsigned long long)tStat.uiSize);
        return ST_ERROR;
    }

    if (tStat.uiSize > 0)
    {
        /* -- [EDIT_HEX]6. file_open() failure guard -- */
        if (file_open(szPath, FILE_MODE_READ, &ptFile) != ST_NO_ERROR)
        {
            LOG_ERROR("file_open failed for '%s'", szPath);
            free(pBuf);
            return ST_ERROR;
        }
        /* -- [EDIT_HEX]7. file_read() failure guard -- */
        if (file_read(ptFile, pBuf, (size_t)tStat.uiSize, &uiRead)
            != ST_NO_ERROR)
        {
            LOG_ERROR("file_read failed for '%s'", szPath);
            file_close(&ptFile);
            free(pBuf);
            return ST_ERROR;
        }
        file_close(&ptFile);
    }

    /* -- [EDIT_HEX]8. success: assign pData/uiSize on the view -- */
    ptV->pData  = pBuf;
    ptV->uiSize = (size_t)tStat.uiSize;
    return ST_NO_ERROR;
}

/* Read 16-bit little-endian at offset off in buffer p */
#define EHEX_BPB16(p, off) \
    ((st_u16_t)((p)[(off)] | ((unsigned)(p)[(off)+1u] << 8)))

/* Read 32-bit big-endian at offset off in buffer p (PRG header) */
#define EHEX_PRG_BE32(p, off) \
    (((st_u32_t)(p)[(off)]     << 24) | ((st_u32_t)(p)[(off)+1u] << 16) \
   | ((st_u32_t)(p)[(off)+2u] <<  8) |  (st_u32_t)(p)[(off)+3u])

/*
 * ehex_classify_by_bpb() - classify structural sectors from sector 0's
 *                           FAT12 BPB (boot/FAT/root dir), deterministic
 *                           and needing no ML pass.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose pData is read; aeSecType[] and the
 *                  iBpbFat1Lba/iBpbFat2Lba/iBpbRootLba/iBpbDataLba
 *                  layout cache are written on success
 *
 * Returns:
 *   ST_TRUE  : sector 0 held a valid BPB, structural sectors classified
 *   ST_FALSE : sector 0 is not a valid BPB, aeSecType[] left untouched
 *              (data sectors stay SECTOR_UNKNOWN either way)
 *
 * This helper is currently called by:
 * - ehex_classify_sectors() - run as Phase 1 of sector classification
 *
 */
static st_bool_t ehex_classify_by_bpb(edit_hex_view_t *ptV)
{
    const st_u8_t *p = ptV->pData;
    st_u16_t bps, res, rde, spf, spt, hds;
    st_u8_t  spc, nfat, media;
    int      iFat1, iRoot, iRootSecs;
    int      iSec, iFatCopy;
    st_u32_t uiSum;
    int      i;
    st_bool_t bBoot;

    bps   = EHEX_BPB16(p, 0x0Bu);
    spc   = p[0x0Du];
    res   = EHEX_BPB16(p, 0x0Eu);
    nfat  = p[0x10u];
    rde   = EHEX_BPB16(p, 0x11u);
    media = p[0x15u];
    spf   = EHEX_BPB16(p, 0x16u);
    spt   = EHEX_BPB16(p, 0x18u);
    hds   = EHEX_BPB16(p, 0x1Au);

    /* -- [EDIT_HEX]9. BPB field validation guard chain (bps/spc/res/
     * nfat/rde/media/spf/spt/hds) -- */
    if (bps != 512u) return ST_FALSE;
    if (spc == 0u || (spc & (spc - 1u)) != 0u) return ST_FALSE;
    if (res < 1u) return ST_FALSE;
    if (nfat < 1u || nfat > 2u) return ST_FALSE;
    if (rde == 0u) return ST_FALSE;
    if (media < 0xF0u) return ST_FALSE;
    if (spf == 0u) return ST_FALSE;
    if (spt < 1u || spt > 11u) return ST_FALSE;
    if (hds < 1u || hds > 2u) return ST_FALSE;

    /* -- [EDIT_HEX]10. sector range computation (FAT1/root LBA) -- */
    /* Sector ranges */
    iFat1     = (int)res;
    iRoot     = iFat1 + (int)nfat * (int)spf;
    iRootSecs = ((int)rde * 32 + 511) / 512;

    /* -- [EDIT_HEX]11. WD1772 bootsector checksum -> boot/noboot -- */
    /* Bootsector: WD1772 checksum determines bootable flag */
    uiSum = 0u;
    for (i = 0; i < 256; i++)
        uiSum += ((st_u32_t)p[i * 2] << 8) | (st_u32_t)p[i * 2 + 1];
    bBoot = ((uiSum & 0xFFFFu) == 0x1234u) ? ST_TRUE : ST_FALSE;
    if (ptV->iSecCount > 0)
        ptV->aeSecType[0] = bBoot ? SECTOR_BOOTSECTOR_BOOT
                                  : SECTOR_BOOTSECTOR_NOBOOT;

    /* -- [EDIT_HEX]12. reserved sectors beyond boot marked NOBOOT -- */
    /* Reserved sectors beyond boot (uncommon, mark as boot) */
    for (iSec = 1; iSec < iFat1 && iSec < ptV->iSecCount; iSec++)
        ptV->aeSecType[iSec] = SECTOR_BOOTSECTOR_NOBOOT;

    /* -- [EDIT_HEX]13. FAT sectors marked (all copies) -- */
    /* FAT sectors (all copies) */
    for (iFatCopy = 0; iFatCopy < (int)nfat; iFatCopy++)
    {
        int iBase = iFat1 + iFatCopy * (int)spf;
        for (iSec = iBase;
             iSec < iBase + (int)spf && iSec < ptV->iSecCount;
             iSec++)
            ptV->aeSecType[iSec] = SECTOR_FAT12;
    }

    /* -- [EDIT_HEX]14. root directory sectors marked -- */
    /* Root directory */
    for (iSec = iRoot;
         iSec < iRoot + iRootSecs && iSec < ptV->iSecCount;
         iSec++)
        ptV->aeSecType[iSec] = SECTOR_DIRECTORY;

    /* -- [EDIT_HEX]15. BPB layout cache assignment for info band -- */
    /* Cache BPB layout for info band (UC24C) */
    ptV->iBpbFat1Lba = iFat1;
    ptV->iBpbFat2Lba = ((int)nfat >= 2) ? iFat1 + (int)spf : -1;
    ptV->iBpbRootLba = iRoot;
    ptV->iBpbDataLba = iRoot + iRootSecs;

    LOG_INFO("BPB layout: boot=0 FAT1=%d..%d root=%d..%d data=%d..",
             iFat1, iFat1 + (int)spf - 1,
             iRoot, iRoot + iRootSecs - 1,
             iRoot + iRootSecs);
    return ST_TRUE;
}

/*
 * ehex_classify_prg_at() - classify iSec and the sectors following it
 *                           as .text/.data/.symbol when iSec starts a
 *                           valid PRG (magic 0x601A, sizes that fit).
 *
 * Parameters:
 *   ptV  [IN/OUT] : view whose pData is read and aeSecType[] is
 *                   written for the sectors covered by the PRG
 *   iSec [IN]     : index of the sector to probe for a PRG header
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_classify_sectors() - run as Phase 2, once per sector whose
 *   first two bytes look like a PRG magic and is still SECTOR_UNKNOWN
 *
 */
static void ehex_classify_prg_at(edit_hex_view_t *ptV, int iSec)
{
    const st_u8_t *p = ptV->pData + (size_t)iSec * SA_SECTOR_SIZE;
    st_u32_t       text_sz, data_sz, sym_sz;
    st_u32_t       text_end, data_end, sym_end;
    st_u32_t       uiTotal, uiFileOff;
    size_t         uiRemain;
    int            nSecs, s;

    text_sz  = EHEX_PRG_BE32(p,  2);
    data_sz  = EHEX_PRG_BE32(p,  6);
    sym_sz   = EHEX_PRG_BE32(p, 14);

    /* -- [EDIT_HEX]16. empty .text guard: not a valid PRG -- */
    if (text_sz == 0u) return; /* empty .text is not a valid PRG */

    uiTotal  = 28u + text_sz + data_sz + sym_sz;
    uiRemain = ptV->uiSize - (size_t)iSec * SA_SECTOR_SIZE;
    /* -- [EDIT_HEX]17. declared size exceeds remaining file guard -- */
    if ((size_t)uiTotal > uiRemain) return; /* sizes corrupt */

    text_end = 28u + text_sz;
    data_end = text_end + data_sz;
    sym_end  = data_end + sym_sz;

    /* -- [EDIT_HEX]18. per-sector section classification loop
     * (.text/.data/.symbol) -- */
    nSecs = (int)((uiTotal + 511u) / 512u);
    for (s = 0; s < nSecs && (iSec + s) < ptV->iSecCount; s++)
    {
        uiFileOff = (st_u32_t)s * 512u;
        if (uiFileOff < text_end)
            ptV->aeSecType[iSec + s] = SECTOR_CODE_DEMO;
        else if (uiFileOff < data_end)
            ptV->aeSecType[iSec + s] = SECTOR_DATA_BINARY;
        else if (uiFileOff < sym_end)
            ptV->aeSecType[iSec + s] = SECTOR_DATA_ASCII;
    }
}

/*
 * ehex_sector_is_subdir() - heuristically detect whether a raw sector
 *                            looks like a FAT12 directory cluster.
 *
 * Parameters:
 *   p [IN] : pointer to the 512-byte sector buffer to inspect
 *
 * Returns:
 *   ST_TRUE  : >= 10 of the 16 directory-entry slots are valid
 *              (printable name, valid attr, or 0x00/0xE5) AND at
 *              least 1 is a real non-zero entry (avoids mistaking a
 *              BSS/zero-filled sector for a directory)
 *   ST_FALSE : otherwise
 *
 * This helper is currently called by:
 * - ehex_classify_sectors() - run as Phase 3, once per sector still
 *   SECTOR_UNKNOWN after the BPB and PRG passes
 *
 */
static st_bool_t ehex_sector_is_subdir(const st_u8_t *p)
{
    int       iValid = 0, iNonZero = 0;
    int       i, j;
    st_u8_t   uiF, uiA;
    st_bool_t bOk;

    /* -- [EDIT_HEX]19. 16-slot directory-entry validity scan loop -- */
    for (i = 0; i < 16; i++)
    {
        uiF = p[i * 32];
        uiA = p[i * 32 + 11];

        if (uiF == 0x00u) { iValid++; continue; }
        if (uiF == 0xE5u) { iValid++; continue; }

        bOk = ST_TRUE;
        for (j = 0; j < 11 && bOk; j++)
        {
            st_u8_t c = p[i * 32 + j];
            bOk = (c >= 0x20u && c <= 0x7Eu) ? ST_TRUE : ST_FALSE;
        }
        if (bOk == ST_TRUE && (uiA & 0xC0u) == 0u)
        {
            iValid++;
            iNonZero++;
        }
    }
    /* -- [EDIT_HEX]20. >=10/16 valid slots AND >=1 real entry threshold -- */
    return (iValid >= 10 && iNonZero >= 1) ? ST_TRUE : ST_FALSE;
}

/*
 * ehex_classify_sectors() - classify every SA_SECTOR_SIZE-byte block of
 *                            pData into aeSecType[] via a 4-phase
 *                            pipeline: BPB-based layout, PRG magic
 *                            scan, subdirectory heuristic, then an ML
 *                            classifier for the remaining sectors.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose pData is scanned; aeSecType[] and
 *                  iSecCount are allocated/populated
 *
 * Returns:
 *   Void - None (non-fatal: any internal failure simply leaves
 *   iSecCount == 0 / aeSecType[] partially filled)
 *
 * This helper is currently called by:
 * - edit_hex_open() - run once, right after the file is loaded
 *
 */
static void ehex_classify_sectors(edit_hex_view_t *ptV)
{
    sector_db_t       *ptDb   = NULL;
    sector_features_t  tFeat;
    sector_match_t     tMatch;
    int                iCount = 0;
    int                iSec;
    int                iTotal;
    const st_u8_t     *pSector;
    st_bool_t          bBpb;

    /* -- [EDIT_HEX]21. no data / smaller than one sector guard -- */
    if (ptV->pData == NULL || ptV->uiSize < SA_SECTOR_SIZE)
        return;

    iTotal = (int)(ptV->uiSize / SA_SECTOR_SIZE);
    /* -- [EDIT_HEX]22. iTotal<=0 guard (unreachable after []21, kept
     * defensive) -- */
    if (iTotal <= 0) return;

    /* -- [EDIT_HEX]23. malloc() failure guard for aeSecType -- */
    ptV->aeSecType = (sector_type_t *)malloc(
                      (size_t)iTotal * sizeof(sector_type_t));
    if (ptV->aeSecType == NULL)
    {
        LOG_ERROR("malloc failed for aeSecType (%d sectors)", iTotal);
        return;
    }
    for (iSec = 0; iSec < iTotal; iSec++)
        ptV->aeSecType[iSec] = SECTOR_UNKNOWN;
    ptV->iSecCount = iTotal;

    /* -- [EDIT_HEX]24. Phase 1: BPB-based structural layout -- */
    /* Phase 1 — BPB layout (reliable for disk images) */
    bBpb = ehex_classify_by_bpb(ptV);

    /* -- [EDIT_HEX]25. Phase 2: PRG magic scan loop -- */
    /* Phase 2 — PRG magic scan (Atari ST executables) */
    for (iSec = 0; iSec < iTotal; iSec++)
    {
        if (ptV->aeSecType[iSec] != SECTOR_UNKNOWN) continue;
        pSector = ptV->pData + (size_t)iSec * SA_SECTOR_SIZE;
        if (pSector[0] == 0x60u && pSector[1] == 0x1Au)
            ehex_classify_prg_at(ptV, iSec);
    }

    /* -- [EDIT_HEX]26. Phase 3: subdirectory scan loop -- */
    /* Phase 3 — Subdirectory scan (data-area dir clusters) */
    for (iSec = 0; iSec < iTotal; iSec++)
    {
        if (ptV->aeSecType[iSec] != SECTOR_UNKNOWN) continue;
        pSector = ptV->pData + (size_t)iSec * SA_SECTOR_SIZE;
        if (ehex_sector_is_subdir(pSector) == ST_TRUE)
            ptV->aeSecType[iSec] = SECTOR_DIRECTORY;
    }

    /* -- [EDIT_HEX]27. Phase 4: sector_db_create() failure guard -- */
    /* Phase 4 — ML classifier for remaining SECTOR_UNKNOWN */
    if (sector_db_create(&ptDb) != ST_NO_ERROR)
    {
        LOG_ERROR("sector_db_create failed — ML pass skipped");
        return;
    }
    sector_db_bootstrap_defaults(ptDb);
    sector_db_load(ptDb, "db/sector_db.bin"); /* ignore absence */

    /* -- [EDIT_HEX]28. Phase 4: ML classify loop over remaining
     * SECTOR_UNKNOWN sectors -- */
    for (iSec = 0; iSec < iTotal; iSec++)
    {
        if (ptV->aeSecType[iSec] != SECTOR_UNKNOWN) continue;

        pSector = ptV->pData + (size_t)iSec * SA_SECTOR_SIZE;
        memset(&tFeat, 0, sizeof(tFeat));
        if (sector_features_extract(pSector,
                                     (st_u32_t)iSec,
                                     &tFeat) == ST_NO_ERROR
        &&  sector_classify(ptDb, &tFeat, pSector,
                             &tMatch, 1, &iCount) == ST_NO_ERROR
        &&  iCount > 0)
        {
            ptV->aeSecType[iSec] = tMatch.eType;
        }
    }
    sector_db_destroy(&ptDb);
    LOG_INFO("sector tinting: %d sectors (BPB=%s)",
             iTotal, bBpb ? "yes" : "no");
}

/*
 * ehex_save() - write ptV->pData back to ptV->szPath and clear bDirty.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose pData/uiSize/szPath are read; bDirty is
 *                  cleared on success
 *
 * Returns:
 *   ST_NO_ERROR : write completed (including the zero-size no-op case)
 *   ST_ERROR    : file_open()/file_write() failure
 *
 * This helper is currently called by:
 * - ehex_handle_key() - run on CTRL+S
 *
 */
static st_error_t ehex_save(edit_hex_view_t *ptV)
{
    file_t *ptFile = NULL;

    /* -- [EDIT_HEX]29. zero-size guard: no-op success -- */
    if (ptV->uiSize == 0) return ST_NO_ERROR;

    /* -- [EDIT_HEX]30. file_open(WRITE) failure guard -- */
    if (file_open(ptV->szPath, FILE_MODE_WRITE, &ptFile) != ST_NO_ERROR)
    {
        LOG_ERROR("file_open(WRITE) failed for '%s'", ptV->szPath);
        return ST_ERROR;
    }
    /* -- [EDIT_HEX]31. file_write() failure guard -- */
    if (file_write(ptFile, ptV->pData, ptV->uiSize) != ST_NO_ERROR)
    {
        LOG_ERROR("file_write failed for '%s'", ptV->szPath);
        file_close(&ptFile);
        return ST_ERROR;
    }
    file_close(&ptFile);
    /* -- [EDIT_HEX]32. success: clear dirty flag + LOG_INFO -- */
    ptV->bDirty = ST_FALSE;
    LOG_INFO("saved '%s' (%zu bytes)", ptV->szPath, ptV->uiSize);
    return ST_NO_ERROR;
}

/* ------------------------------------------------------------------
 * Title and layout
 * ------------------------------------------------------------------ */

/*
 * ehex_update_title() - rebuild the window title from the file
 *                        basename and dirty flag, then apply it.
 *
 * Parameters:
 *   ptV [IN] : view whose szPath/bDirty/hWnd are read
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_handle_key() - run whenever a key edits the buffer or saves
 * - ehex_event_callback() - run on GUI_EVT_PAINT
 *
 */
static void ehex_update_title(edit_hex_view_t *ptV)
{
    char        szTitle[ST_MAX_PATH + 64];
    const char *szBase = ptV->szPath;
    const char *p;

    /* -- [EDIT_HEX]33. basename extraction loop -- */
    for (p = ptV->szPath; *p; p++)
    {
        if (*p == '/' || *p == '\\') szBase = p + 1;
    }
    /* -- [EDIT_HEX]34. title formatting + gui_set_title() -- */
    snprintf(szTitle, sizeof(szTitle),
             "ST4Ever - Hex: %s%s", szBase,
             ptV->bDirty ? " [*]" : "");
    gui_set_title(ptV->hWnd, szTitle);
}

/*
 * ehex_recalc_layout() - recompute the address/hex/ASCII/disasm column
 *                         X offsets from the current cell width.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose iCellW/bShowDisasm are read; iAddrX/
 *                  iHexX/iAsciiX/iDisasmX are written
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_handle_key() - run on F2 (disasm panel toggle changes
 *   bShowDisasm)
 * - ehex_event_callback() - run on GUI_EVT_PAINT, once font metrics
 *   are known
 *
 */
static void ehex_recalc_layout(edit_hex_view_t *ptV)
{
    int iAsciiEnd;

    /* -- [EDIT_HEX]35. addr/hex/ascii column X computation -- */
    /* iAddrX = 0 (address column starts at left edge)                 */
    ptV->iAddrX  = 0;
    /* iHexX = after address column: (ADDR_CHARS + ADDR_PAD) cells     */
    ptV->iHexX   = (EDIT_HEX_ADDR_CHARS + EDIT_HEX_ADDR_PAD)
                   * ptV->iCellW;
    /* iAsciiX = after hex area + separator                            */
    ptV->iAsciiX = ptV->iHexX
                 + (EDIT_HEX_HEX_CHARS + EDIT_HEX_SEP_CHARS)
                 * ptV->iCellW;

    /* -- [EDIT_HEX]36. disasm panel X computation (bShowDisasm
     * branch, UC10) -- */
    /* iDisasmX = after ASCII area + disasm separator                  */
    iAsciiEnd    = ptV->iAsciiX + EDIT_HEX_ASCII_CHARS * ptV->iCellW;
    if (ptV->bShowDisasm)
        ptV->iDisasmX = iAsciiEnd
                      + EDIT_HEX_DISASM_SEP_CHARS * ptV->iCellW;
    else
        ptV->iDisasmX = 0;
}

/*
 * ehex_row_count() - number of hex rows needed to display ptV->pData.
 *
 * Parameters:
 *   ptV [IN] : view whose uiSize is read
 *
 * Returns:
 *   the row count (at least 1, even for an empty file)
 *
 * This helper is currently called by:
 * - ehex_render() - run to bound the visible row loop
 * - ehex_handle_click() - run to clamp a click's row to the buffer
 * - ehex_event_callback() - run on GUI_EVT_SCROLL to clamp iScrollRow
 *
 */
static int ehex_row_count(const edit_hex_view_t *ptV)
{
    /* -- [EDIT_HEX]37. empty file guard: 1 row -- */
    if (ptV->uiSize == 0) return 1;
    /* -- [EDIT_HEX]38. normal row-count ceiling-division formula -- */
    return (int)((ptV->uiSize + EDIT_HEX_BYTES_PER_ROW - 1)
                 / EDIT_HEX_BYTES_PER_ROW);
}

/*
 * ehex_hex_area_h() - pixel height of the hex+disasm area, i.e. the
 *                      window height minus the info band.
 *
 * Parameters:
 *   ptV [IN] : view whose iWndHeight/iCellH are read
 *
 * Returns:
 *   the available height in pixels (falls back to iWndHeight when no
 *   cell metrics are known yet, i.e. iCellH <= 0)
 *
 * This helper is currently called by:
 * - ehex_scroll_to_cursor() - run to bound the visible row count
 * - ehex_disasm_scroll_to_cursor() - run to bound the visible row count
 * - ehex_disasm_render() - run to bound the visible row count
 * - ehex_render() - run to bound the visible row count
 * - ehex_handle_key() - run to bound PAGE_UP/PAGE_DOWN movement
 *
 */
static int ehex_hex_area_h(const edit_hex_view_t *ptV)
{
    int iBandH = (ptV->iCellH > 0)
                 ? HEXED_BAND_ROWS * ptV->iCellH : 0;
    int iAvail = ptV->iWndHeight - iBandH;
    /* -- [EDIT_HEX]39. band-height subtraction + clamp to window height -- */
    return (iAvail > 0) ? iAvail : ptV->iWndHeight;
}

/*
 * ehex_scroll_to_cursor() - clamp iScrollRow so the hex row containing
 *                            uiCursor stays visible.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose uiCursor/iCellH are read; iScrollRow is
 *                  written
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_handle_key() - run after any cursor-moving key
 * - ehex_handle_click() - run after a hex/ASCII click moves the cursor
 * - ehex_jump_to_lba() - run after jumping to a sector's first byte
 * - edit_hex_set_cursor_pos() - run after an external cursor jump
 *   (UC24D label navigation)
 *
 */
static void ehex_scroll_to_cursor(edit_hex_view_t *ptV)
{
    int iCurRow;
    int iVisRows;

    iCurRow  = (int)(ptV->uiCursor / EDIT_HEX_BYTES_PER_ROW);
    iVisRows = (ptV->iCellH > 0)
               ? ehex_hex_area_h(ptV) / ptV->iCellH : 1;
    if (iVisRows < 1) iVisRows = 1;

    /* -- [EDIT_HEX]40. scroll-up clamp (cursor above view) -- */
    if (iCurRow < ptV->iScrollRow)
        ptV->iScrollRow = iCurRow;
    /* -- [EDIT_HEX]41. scroll-down clamp (cursor below view) -- */
    if (iCurRow >= ptV->iScrollRow + iVisRows)
        ptV->iScrollRow = iCurRow - iVisRows + 1;
}

/* ------------------------------------------------------------------
 * Row string builders
 * ------------------------------------------------------------------ */

/*
 * ehex_build_hex_row() - format row iRow of ptV->pData as a
 *                         hex-nibble string ("XX XX ... XX").
 *
 * Parameters:
 *   ptV    [IN]  : view whose pData/uiSize are read
 *   iRow   [IN]  : row index to format
 *   szOut  [OUT] : buffer receiving the formatted row, must be at
 *                  least EDIT_HEX_HEX_CHARS+1 bytes
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_render() - run once per visible row
 *
 */
static void ehex_build_hex_row(const edit_hex_view_t *ptV,
                                int iRow, char *szOut)
{
    int    i;
    size_t uiBase = (size_t)iRow * EDIT_HEX_BYTES_PER_ROW;

    memset(szOut, ' ', EDIT_HEX_HEX_CHARS);
    szOut[EDIT_HEX_HEX_CHARS] = '\0';

    /* -- [EDIT_HEX]42. per-byte-in-range hex nibble formatting -- */
    for (i = 0; i < EDIT_HEX_BYTES_PER_ROW; i++)
    {
        /* Position in the string: col*3 + (col>=8 ? 1 : 0)            */
        int iPos = i * 3 + (i >= 8 ? 1 : 0);
        if (uiBase + (size_t)i < ptV->uiSize)
        {
            unsigned b      = ptV->pData[uiBase + (size_t)i];
            szOut[iPos]     = g_szNib[b >> 4];
            szOut[iPos + 1] = g_szNib[b & 0xF];
        }
        /* else: spaces already set */
    }
}

/*
 * ehex_build_asc_row() - format row iRow of ptV->pData as a
 *                         printable-ASCII string (non-printable bytes
 *                         shown as '.').
 *
 * Parameters:
 *   ptV    [IN]  : view whose pData/uiSize are read
 *   iRow   [IN]  : row index to format
 *   szOut  [OUT] : buffer receiving the formatted row, must be at
 *                  least EDIT_HEX_ASCII_CHARS+1 bytes
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_render() - run once per visible row
 *
 */
static void ehex_build_asc_row(const edit_hex_view_t *ptV,
                                int iRow, char *szOut)
{
    int    i;
    size_t uiBase = (size_t)iRow * EDIT_HEX_BYTES_PER_ROW;

    for (i = 0; i < EDIT_HEX_BYTES_PER_ROW; i++)
    {
        if (uiBase + (size_t)i < ptV->uiSize)
        {
            /* -- [EDIT_HEX]43. byte-in-range -> printable/dot -- */
            unsigned b = ptV->pData[uiBase + (size_t)i];
            szOut[i] = (b >= 0x20 && b < 0x7F) ? (char)b : '.';
        }
        else
        {
            /* -- [EDIT_HEX]44. byte-out-of-range -> space -- */
            szOut[i] = ' ';
        }
    }
    szOut[EDIT_HEX_ASCII_CHARS] = '\0';
}

/* ------------------------------------------------------------------
 * Disassembly cache helpers (UC10)
 * ------------------------------------------------------------------ */

/*
 * ehex_disasm_cache_update() - rebuild the disasm cache window
 *                               centered around uiCursor, then locate
 *                               the cursor's instruction within it.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose pData/uiCursor/atDisasmCache capacity
 *                  are read; atDisasmCache[]/iDisasmCacheCount/
 *                  uiDisasmCacheBase are written
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_handle_key() - run after any key that moves the cursor while
 *   the disasm panel is shown
 * - ehex_event_callback() - run once on GUI_EVT_PAINT to build the
 *   initial cache
 *
 */
static void ehex_disasm_cache_update(edit_hex_view_t *ptV)
{
    size_t uiStart;
    size_t uiAvail;
    size_t uiLines = 0;

    /* -- [EDIT_HEX]45. atDisasmCache NULL guard (UC10) -- */
    if (ptV->atDisasmCache == NULL) return;
    /* -- [EDIT_HEX]46. no data / too-small-to-disassemble guard (UC10) -- */
    if (ptV->pData == NULL || ptV->uiSize < 2)
    {
        ptV->iDisasmCacheCount = 0;
        return;
    }

    /* -- [EDIT_HEX]47. prebuf-window start computation (UC10) -- */
    /* Start PREBUF_BYTES before cursor, aligned to 2-byte boundary    */
    if (ptV->uiCursor > EDIT_HEX_DISASM_PREBUF_BYTES)
        uiStart = (ptV->uiCursor - EDIT_HEX_DISASM_PREBUF_BYTES) & ~1u;
    else
        uiStart = 0u;

    uiAvail               = ptV->uiSize - uiStart;
    ptV->uiDisasmCacheBase = (st_u32_t)uiStart;

    /* -- [EDIT_HEX]48. disasm_range() call + cache line count (UC10) -- */
    disasm_range(ptV->pData + uiStart,
                 uiAvail,
                 (st_u32_t)uiStart,
                 ptV->atDisasmCache,
                 (size_t)EDIT_HEX_DISASM_CACHE_LINES,
                 &uiLines);
    ptV->iDisasmCacheCount = (int)uiLines;

    ehex_disasm_find_cursor(ptV);
}

/*
 * ehex_disasm_find_cursor() - locate the cached instruction that
 *                              contains uiCursor and scroll the
 *                              disasm panel to it.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose atDisasmCache[]/iDisasmCacheCount/
 *                  uiCursor are read; iDisasmCursorIdx is written
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_disasm_cache_update() - run after the cache is rebuilt
 * - ehex_handle_key() - run after a key moves the cursor
 * - ehex_handle_click() - run after a click moves the cursor
 * - ehex_jump_to_lba() - run after jumping to a sector's first byte
 * - edit_hex_set_cursor_pos() - run after an external cursor jump
 *   (UC24D label navigation)
 *
 */
static void ehex_disasm_find_cursor(edit_hex_view_t *ptV)
{
    int      i;
    st_u32_t uiCur  = (st_u32_t)ptV->uiCursor;
    int      iCount = ptV->iDisasmCacheCount;

    ptV->iDisasmCursorIdx = 0;
    /* -- [EDIT_HEX]49. empty cache guard (UC10) -- */
    if (iCount <= 0) return;

    /* -- [EDIT_HEX]50. scan loop: find instruction containing cursor
     * (UC10) -- */
    for (i = 0; i < iCount - 1; i++)
    {
        st_u32_t uiNext = ptV->atDisasmCache[i + 1].uiAddr;
        if (ptV->atDisasmCache[i].uiAddr <= uiCur && uiCur < uiNext)
        {
            ptV->iDisasmCursorIdx = i;
            ehex_disasm_scroll_to_cursor(ptV);
            return;
        }
    }
    /* -- [EDIT_HEX]51. cursor at/past last cached instruction (UC10) -- */
    /* Cursor is at or past the last cached instruction */
    ptV->iDisasmCursorIdx = iCount - 1;
    ehex_disasm_scroll_to_cursor(ptV);
}

/*
 * ehex_disasm_scroll_to_cursor() - clamp iDisasmScrollRow so the
 *                                   instruction at iDisasmCursorIdx
 *                                   stays visible in the disasm panel.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose iDisasmCursorIdx/iCellH are read;
 *                  iDisasmScrollRow is written
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_disasm_find_cursor() - run after the cursor's cache index
 *   is (re)located
 * - ehex_handle_key() - run on UP/DOWN/PAGE_UP/PAGE_DOWN while the
 *   cursor is in the disasm zone
 *
 */
static void ehex_disasm_scroll_to_cursor(edit_hex_view_t *ptV)
{
    int iVisRows;
    int iIdx = ptV->iDisasmCursorIdx;

    iVisRows = (ptV->iCellH > 0)
               ? ehex_hex_area_h(ptV) / ptV->iCellH : 1;
    if (iVisRows < 1) iVisRows = 1;

    /* -- [EDIT_HEX]52. scroll-up/down clamp + floor at 0 (UC10) -- */
    if (iIdx < ptV->iDisasmScrollRow)
        ptV->iDisasmScrollRow = iIdx;
    if (iIdx >= ptV->iDisasmScrollRow + iVisRows)
        ptV->iDisasmScrollRow = iIdx - iVisRows + 1;
    if (ptV->iDisasmScrollRow < 0)
        ptV->iDisasmScrollRow = 0;
}

/*
 * ehex_disasm_render() - draw the disassembly panel (separator +
 *                         cached instruction lines, cursor row
 *                         highlighted).
 *
 * Parameters:
 *   ptV [IN] : view whose atDisasmCache[]/iDisasmCacheCount/
 *              iDisasmScrollRow/iDisasmCursorIdx are read and drawn
 *              via ptV->hRenderer
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_render() - run when bShowDisasm is TRUE
 *
 */
static void ehex_disasm_render(edit_hex_view_t *ptV)
{
    int             iVisRows;
    int             iRow;
    int             iAbsRow;
    float           fY;
    int             iSep2X;
    float           fPanelW;
    renderer_rect_t tRect;
    char            szText[DISASM_LINE_MAX];

    /* -- [EDIT_HEX]53. panel-hidden / no-renderer guard (UC10) -- */
    if (ptV->iDisasmX <= 0 || ptV->hRenderer == NULL) return;

    iSep2X   = ptV->iAsciiX + EDIT_HEX_ASCII_CHARS * ptV->iCellW;
    /* 2026-07-29 fix: fCellW, not the truncated iCellW - same CLIP
     * box under-sizing issue as the hex row (see ehex_render()); an
     * instruction/operand string can be truncated near the right
     * edge of the panel otherwise. */
    fPanelW  = (float)EDIT_HEX_DISASM_PANEL_CHARS * ptV->fCellW;
    iVisRows = (ptV->iCellH > 0)
               ? ehex_hex_area_h(ptV) / ptV->iCellH : 1;
    if (iVisRows < 1) iVisRows = 1;

    /* Separator background */
    tRect.fX = (float)iSep2X;
    tRect.fY = 0.0f;
    tRect.fW = (float)(EDIT_HEX_DISASM_SEP_CHARS * ptV->iCellW);
    tRect.fH = (float)ptV->iWndHeight;
    renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrDisasmSepBg);

    /* Separator text " | " drawn on each row */

    /* -- [EDIT_HEX]54. separator background + per-row render loop
     * (UC10) -- */
    for (iRow = 0; iRow < iVisRows; iRow++)
    {
        iAbsRow = ptV->iDisasmScrollRow + iRow;
        if (iAbsRow < 0 || iAbsRow >= ptV->iDisasmCacheCount)
            break;

        fY = (float)(iRow * ptV->iCellH);

        /* Separator text */
        tRect.fX = (float)iSep2X;
        tRect.fY = fY;
        tRect.fW = (float)(EDIT_HEX_DISASM_SEP_CHARS * ptV->iCellW);
        tRect.fH = (float)ptV->iCellH;
        renderer_draw_text(ptV->hRenderer, " | ", &tRect,
                           &g_clrSep, RENDERER_FONT_MONO,
                           RENDERER_ALIGN_LEFT);

        /* -- [EDIT_HEX]55. highlight bar for cursor instruction (UC10) -- */
        /* Highlight bar for cursor instruction */
        if (iAbsRow == ptV->iDisasmCursorIdx)
        {
            tRect.fX = (float)ptV->iDisasmX;
            tRect.fY = fY;
            tRect.fW = fPanelW;
            tRect.fH = (float)ptV->iCellH;
            renderer_fill_rect(ptV->hRenderer, &tRect,
                               (ptV->eZone == HEX_ZONE_DISASM)
                               ? &g_clrDisasmHL : &g_clrCurRow);
        }

        /* Instruction text: "$XXXXXX %-8s %s"                         */
        snprintf(szText, sizeof(szText), "$%06X %-8s %s",
                 (unsigned)ptV->atDisasmCache[iAbsRow].uiAddr,
                 ptV->atDisasmCache[iAbsRow].szMnemonic,
                 ptV->atDisasmCache[iAbsRow].szOperands);

        /* -- [EDIT_HEX]56. text color selection: cursor/valid/DC.W
         * (UC10) -- */
        {
            const renderer_color_t *ptClr;

            if (iAbsRow == ptV->iDisasmCursorIdx
            &&  ptV->eZone == HEX_ZONE_DISASM)
                ptClr = &g_clrCurTxt;
            else if (ptV->atDisasmCache[iAbsRow].bValid)
                ptClr = &g_clrDisasm;
            else
                ptClr = &g_clrDisasmDC;

            tRect.fX = (float)ptV->iDisasmX;
            tRect.fY = fY;
            tRect.fW = fPanelW;
            tRect.fH = (float)ptV->iCellH;
            renderer_draw_text(ptV->hRenderer, szText, &tRect,
                               ptClr, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
        }
    }
}

/* ------------------------------------------------------------------
 * Info band helpers (UC24C)
 * ------------------------------------------------------------------ */

/*
 * ehex_band_sync() - refresh szBandNote/iBandNotePos from ptAnnot for
 *                     the sector under the cursor.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose uiCursor/ptAnnot/eZone are read;
 *                  szBandNote/iBandNotePos/iBandLastSec are written
 *
 * Returns:
 *   Void - None (no-op while eZone is HEX_ZONE_BAND_NOTE, to preserve
 *   the in-progress edit buffer; also a no-op when the cursor is
 *   still within the previously synced sector)
 *
 * This helper is currently called by:
 * - ehex_render() - run once per frame, before ehex_render_band()
 * - ehex_handle_key() - run after a key moves the cursor to a
 *   different sector
 * - ehex_handle_click() - run after a click moves the cursor to a
 *   different sector
 *
 */
static void ehex_band_sync(edit_hex_view_t *ptV)
{
    int                   iCurSec;
    const annot_sector_t *ptSec;

    /* -- [EDIT_HEX]57. note-edit zone no-op guard (preserve buffer) -- */
    if (ptV->eZone == HEX_ZONE_BAND_NOTE)
        return;

    iCurSec = (int)(ptV->uiCursor / SA_SECTOR_SIZE);
    /* -- [EDIT_HEX]58. same-sector no-op guard -- */
    if (iCurSec == ptV->iBandLastSec)
        return;

    /* -- [EDIT_HEX]59. sync note buffer from annotation / clear -- */
    ptV->iBandLastSec = iCurSec;
    ptSec = image_annot_get_sector(ptV->ptAnnot, iCurSec);
    if (ptSec != NULL)
    {
        strncpy(ptV->szBandNote, ptSec->szNotes,
                ANNOT_NOTE_MAX - 1);
        ptV->szBandNote[ANNOT_NOTE_MAX - 1] = '\0';
    }
    else
    {
        ptV->szBandNote[0] = '\0';
    }
    ptV->iBandNotePos = (int)strlen(ptV->szBandNote);
}

/*
 * ehex_render_band() - draw the two-row info band at the bottom of
 *                       the window: row 1 is the current sector's
 *                       LBA/type/BPB layout, row 2 is its annotation
 *                       note (editable when eZone is BAND_NOTE).
 *
 * Parameters:
 *   ptV [IN] : view whose uiCursor, aeSecType[], the iBpb* layout
 *              cache, ptAnnot and szBandNote are read and drawn via
 *              ptV->hRenderer
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_render() - run once per frame, after ehex_band_sync()
 *
 */
static void ehex_render_band(edit_hex_view_t *ptV)
{
    renderer_rect_t         tRect;
    char                    szLine1[160];
    char                    szLine2[ANNOT_NOTE_MAX + 32];
    char                    szBuf[ANNOT_NOTE_MAX + 4];
    int                     iBandH;
    int                     iTop;
    int                     iCurSec;
    const char             *szTypeName;
    const annot_sector_t   *ptSec;
    int                     iPos;
    int                     iLen;
    char                    szLbl[12];
    char                   *pHit;
    int                     iL;
    int                     iSec;
    int                     iLba;
    int                     iLblLen;
    size_t                  uiLen;
    char                    szChip[12];

    /* -- [EDIT_HEX]60. no-renderer / no-metrics guard -- */
    if (ptV->hRenderer == NULL || ptV->iCellH <= 0)
        return;

    iBandH  = HEXED_BAND_ROWS * ptV->iCellH;
    iTop    = ptV->iWndHeight - iBandH;
    if (iTop < 0)
        iTop = 0;

    iCurSec = (int)(ptV->uiCursor / SA_SECTOR_SIZE);

    /* -- [EDIT_HEX]61. band background + top separator draw -- */
    /* -- Background ------------------------------------------------- */
    tRect.fX = 0.0f;
    tRect.fY = (float)iTop;
    tRect.fW = (float)ptV->iWndWidth;
    tRect.fH = (float)iBandH;
    renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrBandBg);

    /* Separator line at top of band */
    tRect.fX = 0.0f;
    tRect.fY = (float)iTop;
    tRect.fW = (float)ptV->iWndWidth;
    tRect.fH = 1.0f;
    renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrSep);

    /* -- [EDIT_HEX]62. row1 text formatting: dual-FAT / single-FAT /
     * no-BPB branch -- */
    /* -- Row 1: sector info + BPB layout ----------------------------- */
    szTypeName = "—";
    if (ptV->iSecCount > 0
    &&  iCurSec >= 0 && iCurSec < ptV->iSecCount)
        szTypeName = sector_type_name(ptV->aeSecType[iCurSec]);

    if (ptV->iBpbFat1Lba >= 0)
    {
        if (ptV->iBpbFat2Lba >= 0)
            snprintf(szLine1, sizeof(szLine1),
                     " Sec %-4d  %-22s  "
                     "FAT1@%d  FAT2@%d  Root@%d  Data@%d",
                     iCurSec, szTypeName,
                     ptV->iBpbFat1Lba,
                     ptV->iBpbFat2Lba,
                     ptV->iBpbRootLba,
                     ptV->iBpbDataLba);
        else
            snprintf(szLine1, sizeof(szLine1),
                     " Sec %-4d  %-22s  "
                     "FAT1@%d  Root@%d  Data@%d",
                     iCurSec, szTypeName,
                     ptV->iBpbFat1Lba,
                     ptV->iBpbRootLba,
                     ptV->iBpbDataLba);
    }
    else
    {
        snprintf(szLine1, sizeof(szLine1),
                 " Sec %-4d  %s",
                 iCurSec, szTypeName);
    }

    /* -- [EDIT_HEX]63. BPB label detection FAT1/FAT2/Root/Data (P49) -- */
    /* -- UC24D: locate BPB labels and append JSON chips --------------- */
    ptV->iBandLabelCount = 0;
    if (ptV->iBpbFat1Lba >= 0 && ptV->iCellW > 0)
    {
        snprintf(szLbl, sizeof(szLbl), "FAT1@%d", ptV->iBpbFat1Lba);
        pHit = strstr(szLine1, szLbl);
        if (pHit != NULL)
        {
            ptV->aiBandLabelX[ptV->iBandLabelCount]   =
                (int)(pHit - szLine1) * ptV->iCellW;
            ptV->aiBandLabelLba[ptV->iBandLabelCount] =
                ptV->iBpbFat1Lba;
            strncpy(ptV->aszBandLabelText[ptV->iBandLabelCount],
                    szLbl, 11);
            ptV->aszBandLabelText[ptV->iBandLabelCount][11] = '\0';
            ptV->iBandLabelCount++;
        }
        if (ptV->iBpbFat2Lba >= 0)
        {
            snprintf(szLbl, sizeof(szLbl), "FAT2@%d", ptV->iBpbFat2Lba);
            pHit = strstr(szLine1, szLbl);
            if (pHit != NULL
            &&  ptV->iBandLabelCount < HEXED_BAND_MAX_LABELS)
            {
                ptV->aiBandLabelX[ptV->iBandLabelCount]   =
                    (int)(pHit - szLine1) * ptV->iCellW;
                ptV->aiBandLabelLba[ptV->iBandLabelCount] =
                    ptV->iBpbFat2Lba;
                strncpy(ptV->aszBandLabelText[ptV->iBandLabelCount],
                        szLbl, 11);
                ptV->aszBandLabelText[ptV->iBandLabelCount][11] = '\0';
                ptV->iBandLabelCount++;
            }
        }
        snprintf(szLbl, sizeof(szLbl), "Root@%d", ptV->iBpbRootLba);
        pHit = strstr(szLine1, szLbl);
        if (pHit != NULL && ptV->iBandLabelCount < HEXED_BAND_MAX_LABELS)
        {
            ptV->aiBandLabelX[ptV->iBandLabelCount]   =
                (int)(pHit - szLine1) * ptV->iCellW;
            ptV->aiBandLabelLba[ptV->iBandLabelCount] = ptV->iBpbRootLba;
            strncpy(ptV->aszBandLabelText[ptV->iBandLabelCount],
                    szLbl, 11);
            ptV->aszBandLabelText[ptV->iBandLabelCount][11] = '\0';
            ptV->iBandLabelCount++;
        }
        snprintf(szLbl, sizeof(szLbl), "Data@%d", ptV->iBpbDataLba);
        pHit = strstr(szLine1, szLbl);
        if (pHit != NULL && ptV->iBandLabelCount < HEXED_BAND_MAX_LABELS)
        {
            ptV->aiBandLabelX[ptV->iBandLabelCount]   =
                (int)(pHit - szLine1) * ptV->iCellW;
            ptV->aiBandLabelLba[ptV->iBandLabelCount] = ptV->iBpbDataLba;
            strncpy(ptV->aszBandLabelText[ptV->iBandLabelCount],
                    szLbl, 11);
            ptV->aszBandLabelText[ptV->iBandLabelCount][11] = '\0';
            ptV->iBandLabelCount++;
        }
    }
    /* -- [EDIT_HEX]64. JSON labeled_sectors "[N]" chip append loop (P49) -- */
    /* Append JSON labeled_sectors as "[N]" chips to row 1 */
    if (ptV->ptAnnot != NULL)
    {
        uiLen = strlen(szLine1);
        for (iSec = 0;
             iSec < ptV->ptAnnot->iSectorCount
             && ptV->iBandLabelCount < HEXED_BAND_MAX_LABELS;
             iSec++)
        {
            iLba = ptV->ptAnnot->atSectors[iSec].iLba;
            snprintf(szChip, sizeof(szChip), " [%d]", iLba);
            if (uiLen + strlen(szChip) >= sizeof(szLine1) - 1u)
                break;
            /* '[' starts one char past the leading space */
            ptV->aiBandLabelX[ptV->iBandLabelCount]   =
                (int)(uiLen + 1u) * ptV->iCellW;
            ptV->aiBandLabelLba[ptV->iBandLabelCount] = iLba;
            snprintf(ptV->aszBandLabelText[ptV->iBandLabelCount],
                     12, "[%d]", iLba);
            ptV->iBandLabelCount++;
            strncat(szLine1, szChip,
                    sizeof(szLine1) - uiLen - 1u);
            uiLen = strlen(szLine1);
        }
    }

    /* -- [EDIT_HEX]65. row1 base text draw + label overlay draw (P49) -- */
    /* Row 1: full text in normal colour, then labels overlaid in link  */
    tRect.fX = 0.0f;
    tRect.fY = (float)iTop;
    tRect.fW = (float)ptV->iWndWidth;
    tRect.fH = (float)ptV->iCellH;
    renderer_draw_text(ptV->hRenderer, szLine1, &tRect,
                       &g_clrBandText, RENDERER_FONT_MONO,
                       RENDERER_ALIGN_LEFT);
    if (ptV->iBandLabelCount > 0 && ptV->iCellW > 0)
    {
        for (iL = 0; iL < ptV->iBandLabelCount; iL++)
        {
            iLblLen = (int)strlen(ptV->aszBandLabelText[iL]);
            tRect.fX = (float)ptV->aiBandLabelX[iL];
            tRect.fY = (float)iTop;
            tRect.fW = (float)(iLblLen * ptV->iCellW);
            tRect.fH = (float)ptV->iCellH;
            renderer_draw_text(ptV->hRenderer,
                               ptV->aszBandLabelText[iL], &tRect,
                               &g_clrBandLink, RENDERER_FONT_MONO,
                               RENDERER_ALIGN_LEFT);
        }
    }

    /* -- [EDIT_HEX]66. row2 note rendering: edit buffer / saved note /
     * placeholder branch -- */
    /* -- Row 2: annotation note -------------------------------------- */
    ptSec = image_annot_get_sector(ptV->ptAnnot, iCurSec);

    if (ptV->eZone == HEX_ZONE_BAND_NOTE)
    {
        /* Show edit buffer with insertion cursor '|' */
        iPos = ptV->iBandNotePos;
        iLen = (int)strlen(ptV->szBandNote);
        if (iPos < 0)      iPos = 0;
        if (iPos > iLen)   iPos = iLen;

        memcpy(szBuf, ptV->szBandNote, (size_t)iPos);
        szBuf[iPos] = '|';
        memcpy(szBuf + iPos + 1,
               ptV->szBandNote + iPos,
               (size_t)(iLen - iPos) + 1u); /* +1 for NUL */

        snprintf(szLine2, sizeof(szLine2), " Note> %s", szBuf);
    }
    else if (ptSec != NULL && ptSec->szNotes[0] != '\0')
    {
        snprintf(szLine2, sizeof(szLine2),
                 " Note: %s", ptSec->szNotes);
    }
    else
    {
        snprintf(szLine2, sizeof(szLine2),
                 " Note: (none — CTRL+N or click to annotate)");
    }

    tRect.fX = 0.0f;
    tRect.fY = (float)(iTop + ptV->iCellH);
    tRect.fW = (float)ptV->iWndWidth;
    tRect.fH = (float)ptV->iCellH;
    renderer_draw_text(ptV->hRenderer, szLine2, &tRect,
                       (ptV->eZone == HEX_ZONE_BAND_NOTE)
                       ? &g_clrBandNoteActive : &g_clrBandNote,
                       RENDERER_FONT_MONO,
                       RENDERER_ALIGN_LEFT);
}

/* ------------------------------------------------------------------
 * Rendering
 * ------------------------------------------------------------------ */

/*
 * ehex_render() - draw one full frame: address/hex/ASCII columns,
 *                  the optional disasm panel, then the info band.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose buffers/cursor/scroll state are read
 *                  and drawn via ptV->hRenderer
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_event_callback() - run on GUI_EVT_PAINT
 *
 */
static void ehex_render(edit_hex_view_t *ptV)
{
    int    iVisRows;
    int    iRowCount;
    int    iRow;
    int    iAbsRow;
    float  fY;
    char   szHex[EDIT_HEX_HEX_CHARS + 1];
    char   szAsc[EDIT_HEX_ASCII_CHARS + 1];
    char   szAddr[16];
    char   szCur[3];
    renderer_rect_t tRect;
    int    iCurRow;
    int    iCurCol;
    float  fHexCurX;
    float  fAscCurX;
    int    iSepX;

    /* -- [EDIT_HEX]67. no-renderer guard -- */
    if (ptV->hRenderer == NULL) return;

    iVisRows = (ptV->iCellH > 0)
               ? ehex_hex_area_h(ptV) / ptV->iCellH : 1;
    iRowCount = ehex_row_count(ptV);
    iCurRow   = (int)(ptV->uiCursor / EDIT_HEX_BYTES_PER_ROW);
    iCurCol   = (int)(ptV->uiCursor % EDIT_HEX_BYTES_PER_ROW);
    iSepX     = ptV->iHexX + EDIT_HEX_HEX_CHARS * ptV->iCellW;

    /* Hex/ASCII cursor X (2026-07-29 fix): computed in float from
     * fCellW, not the truncated int iCellW - the hex row string is a
     * single continuous DrawText call laid out by the font's real,
     * fractional per-character advance (DWRITE_MEASURING_MODE_NATURAL,
     * win_D2D.c), so a position derived from the truncated int grid
     * drifts away from where that character actually renders as the
     * column index grows (see 2026-07-29 diagnostic session,
     * use_case_09.c TC-HEX-120..124). */
    /* Hex cursor X: col*3 + (col>=8?1:0) + nibble → cell             */
    fHexCurX = (float)ptV->iHexX
             + (float)(iCurCol * 3 + (iCurCol >= 8 ? 1 : 0)
                       + ptV->iNibble) * ptV->fCellW;
    /* ASCII cursor X */
    fAscCurX = (float)ptV->iAsciiX + (float)iCurCol * ptV->fCellW;

    renderer_begin_draw(ptV->hRenderer, &g_clrBg);

    /* -- [EDIT_HEX]68. address gutter + hex/ascii separator background
     * draw -- */
    /* Address gutter background */
    tRect.fX = 0.0f;
    tRect.fY = 0.0f;
    tRect.fW = (float)ptV->iHexX;
    tRect.fH = (float)ptV->iWndHeight;
    renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrAddrBg);

    /* Separator background between hex and ASCII */
    tRect.fX = (float)iSepX;
    tRect.fW = (float)(EDIT_HEX_SEP_CHARS * ptV->iCellW);
    tRect.fY = 0.0f;
    tRect.fH = (float)ptV->iWndHeight;
    renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrAddrBg);

    for (iRow = 0; iRow < iVisRows; iRow++)
    {
        iAbsRow = ptV->iScrollRow + iRow;
        if (iAbsRow >= iRowCount) break;

        fY = (float)(iRow * ptV->iCellH);

        /* -- [EDIT_HEX]69. per-row sector tint draw (P46) -- */
        /* Sector tint (UC24B) — drawn before cursor-row highlight       */
        if (ptV->iSecCount > 0)
        {
            int iSec = (iAbsRow * EDIT_HEX_BYTES_PER_ROW)
                       / (int)SA_SECTOR_SIZE;
            if (iSec < ptV->iSecCount
            &&  ptV->aeSecType[iSec] != SECTOR_UNKNOWN)
            {
                tRect.fX = (float)ptV->iHexX;
                tRect.fY = fY;
                tRect.fW = (float)(ptV->iAsciiX - ptV->iHexX
                                   + EDIT_HEX_ASCII_CHARS * ptV->iCellW);
                tRect.fH = (float)ptV->iCellH;
                renderer_fill_rect(ptV->hRenderer, &tRect,
                                   &g_aSecTint[ptV->aeSecType[iSec]]);
            }
        }

        /* -- [EDIT_HEX]70. current-row highlight draw -- */
        /* Current-row highlight */
        if (iAbsRow == iCurRow)
        {
            tRect.fX = (float)ptV->iHexX;
            tRect.fY = fY;
            tRect.fW = (float)(ptV->iAsciiX - ptV->iHexX
                                + EDIT_HEX_ASCII_CHARS * ptV->iCellW);
            tRect.fH = (float)ptV->iCellH;
            renderer_fill_rect(ptV->hRenderer, &tRect, &g_clrCurRow);
        }

        /* -- [EDIT_HEX]71. address/hex/separator/ASCII row draw -- */
        /* Address */
        snprintf(szAddr, sizeof(szAddr), "%06X:",
                 (unsigned)(iAbsRow * EDIT_HEX_BYTES_PER_ROW));
        tRect.fX = 0.0f;
        tRect.fY = fY;
        tRect.fW = (float)ptV->iHexX;
        tRect.fH = (float)ptV->iCellH;
        renderer_draw_text(ptV->hRenderer, szAddr, &tRect,
                           &g_clrAddr, RENDERER_FONT_MONO,
                           RENDERER_ALIGN_LEFT);

        /* Hex bytes */
        ehex_build_hex_row(ptV, iAbsRow, szHex);
        tRect.fX = (float)ptV->iHexX;
        tRect.fY = fY;
        /* 2026-07-29 fix: fCellW (real font advance), not the
         * truncated iCellW - otherwise this CLIP box (see
         * D2D1_DRAW_TEXT_OPTIONS_CLIP, win_D2D.c) ends up narrower
         * than what DirectWrite actually needs to lay out all
         * EDIT_HEX_HEX_CHARS columns, silently cutting off the last
         * byte(s) of every row. */
        tRect.fW = (float)EDIT_HEX_HEX_CHARS * ptV->fCellW;
        tRect.fH = (float)ptV->iCellH;
        renderer_draw_text(ptV->hRenderer, szHex, &tRect,
                           &g_clrHex, RENDERER_FONT_MONO,
                           RENDERER_ALIGN_LEFT);

        /* Separator text " | " */
        tRect.fX = (float)iSepX;
        tRect.fW = (float)(EDIT_HEX_SEP_CHARS * ptV->iCellW);
        renderer_draw_text(ptV->hRenderer, " | ", &tRect,
                           &g_clrSep, RENDERER_FONT_MONO,
                           RENDERER_ALIGN_LEFT);

        /* ASCII chars — draw each char with its own color              */
        ehex_build_asc_row(ptV, iAbsRow, szAsc);
        {
            int    iC;
            size_t uiBase = (size_t)iAbsRow * EDIT_HEX_BYTES_PER_ROW;
            for (iC = 0; iC < EDIT_HEX_BYTES_PER_ROW; iC++)
            {
                char szOne[2] = { szAsc[iC], '\0' };
                const renderer_color_t *ptClr =
                    (uiBase + (size_t)iC < ptV->uiSize
                     && szAsc[iC] != '.')
                    ? &g_clrAscii : &g_clrDot;
                tRect.fX = (float)(ptV->iAsciiX + iC * ptV->iCellW);
                tRect.fY = fY;
                tRect.fW = (float)ptV->iCellW;
                tRect.fH = (float)ptV->iCellH;
                renderer_draw_text(ptV->hRenderer, szOne, &tRect,
                                   ptClr, RENDERER_FONT_MONO,
                                   RENDERER_ALIGN_LEFT);
            }
        }

        /* -- [EDIT_HEX]72. cursor overlay draw: HEX zone / ASCII zone -- */
        /* Cursor overlay on the current row                            */
        if (iAbsRow == iCurRow)
        {
            if (ptV->eZone == HEX_ZONE_HEX
            &&  ptV->uiCursor < ptV->uiSize)
            {
                /* Filled rect over cursor nibble */
                tRect.fX = fHexCurX;
                tRect.fY = fY;
                tRect.fW = ptV->fCellW;
                tRect.fH = (float)ptV->iCellH;
                renderer_fill_rect(ptV->hRenderer, &tRect,
                                   &g_clrCurHex);
                /* Re-draw nibble char in contrast color */
                if (ptV->uiCursor < ptV->uiSize)
                {
                    unsigned b = ptV->pData[ptV->uiCursor];
                    szCur[0] = (ptV->iNibble == 0)
                               ? g_szNib[b >> 4]
                               : g_szNib[b & 0xF];
                    szCur[1] = '\0';
                    renderer_draw_text(ptV->hRenderer, szCur, &tRect,
                                       &g_clrCurTxt,
                                       RENDERER_FONT_MONO,
                                       RENDERER_ALIGN_LEFT);
                }
            }

            if (ptV->eZone == HEX_ZONE_ASCII
            &&  ptV->uiCursor < ptV->uiSize)
            {
                unsigned b = ptV->pData[ptV->uiCursor];
                tRect.fX = fAscCurX;
                tRect.fY = fY;
                tRect.fW = ptV->fCellW;
                tRect.fH = (float)ptV->iCellH;
                renderer_fill_rect(ptV->hRenderer, &tRect,
                                   &g_clrCurAsc);
                szCur[0] = (b >= 0x20 && b < 0x7F)
                           ? (char)b : '.';
                szCur[1] = '\0';
                renderer_draw_text(ptV->hRenderer, szCur, &tRect,
                                   &g_clrCurTxt,
                                   RENDERER_FONT_MONO,
                                   RENDERER_ALIGN_LEFT);
            }
        }
    }

    /* -- [EDIT_HEX]73. disasm panel render dispatch (bShowDisasm, UC10) -- */
    /* Disassembly panel (UC10) */
    if (ptV->bShowDisasm)
        ehex_disasm_render(ptV);

    /* -- [EDIT_HEX]74. info band sync + render call -- */
    /* Info band (UC24C) */
    ehex_band_sync(ptV);
    ehex_render_band(ptV);

    renderer_end_draw(ptV->hRenderer);
}

/* ------------------------------------------------------------------
 * Cursor movement helpers
 * ------------------------------------------------------------------ */

/*
 * ehex_move() - move uiCursor by iDelta bytes, clamped to
 *                [0, uiSize-1], and reset the nibble sub-position.
 *
 * Parameters:
 *   ptV    [IN/OUT] : view whose uiCursor/iNibble are written
 *   iDelta [IN]     : signed byte offset to move by
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_handle_key() - run on UP/DOWN/PAGE_UP/PAGE_DOWN in the
 *   HEX/ASCII zones
 *
 */
static void ehex_move(edit_hex_view_t *ptV, int iDelta)
{
    /* -- [EDIT_HEX]75. cursor delta clamp to [0, uiSize-1] -- */
    long long iNew = (long long)ptV->uiCursor + iDelta;
    if (iNew < 0) iNew = 0;
    if (ptV->uiSize > 0 && (size_t)iNew >= ptV->uiSize)
        iNew = (long long)(ptV->uiSize - 1);
    ptV->uiCursor = (size_t)iNew;
    ptV->iNibble  = 0;
}

/* ------------------------------------------------------------------
 * Key handler
 * ------------------------------------------------------------------ */

/*
 * ehex_handle_key() - dispatch a GUI_EVT_KEY_DOWN event to cursor
 *                      navigation, nibble/byte editing, CTRL+S save,
 *                      F2 disasm toggle, TAB zone switch and band
 *                      note editing, depending on the current eZone.
 *
 * Parameters:
 *   ptV    [IN/OUT] : view whose cursor/edit/zone/dirty state is
 *                     updated
 *   eKey   [IN]     : decoded navigation/control key
 *   cChar  [IN]     : decoded printable character, if any
 *   uiMods [IN]     : modifier bitmask (GUI_MOD_*)
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_event_callback() - run on GUI_EVT_KEY_DOWN
 *
 */
static void ehex_handle_key(edit_hex_view_t *ptV,
                             gui_key_t eKey, char cChar,
                             st_u8_t uiMods)
{
    int       bCtrl    = (uiMods & GUI_MOD_CTRL) != 0;
    int       iVisRows;
    int       iCount;
    int       iIdx;
    size_t    uiRowStart;
    size_t    uiRowEnd;
    int       iCurCol;

    iVisRows = (ptV->iCellH > 0)
               ? ehex_hex_area_h(ptV) / ptV->iCellH : 10;
    if (iVisRows < 1) iVisRows = 1;

    /* -- [EDIT_HEX]76. F2 toggle disasm panel (all zones, UC10) -- */
    /* --- F2: toggle disasm panel (all zones) ---------------------- */
    if (eKey == GUI_KEY_F2)
    {
        ptV->bShowDisasm = (ptV->bShowDisasm == ST_TRUE)
                           ? ST_FALSE : ST_TRUE;
        if (ptV->eZone == HEX_ZONE_DISASM)
        {
            ptV->eZone   = HEX_ZONE_HEX;
            ptV->iNibble = 0;
        }
        ehex_recalc_layout(ptV);
        if (ptV->bShowDisasm)
            ehex_disasm_cache_update(ptV);
        gui_invalidate(ptV->hWnd);
        return;
    }

    /* -- [EDIT_HEX]77. CTRL shortcuts guard (all zones) -- */
    /* --- CTRL shortcuts (all zones) ------------------------------- */
    if (bCtrl && eKey >= GUI_KEY_PRINTABLE)
    {
        int iLetter = (int)(eKey - GUI_KEY_PRINTABLE);
        /* -- [EDIT_HEX]78. CTRL+S: save file + save annotation note -- */
        if (iLetter == 'S' || iLetter == 's')
        {
            if (ptV->bDirty)
            {
                if (ehex_save(ptV) == ST_NO_ERROR)
                    ehex_update_title(ptV);
                else
                    LOG_ERROR("save failed for '%s'", ptV->szPath);
            }
            /* Save annotation when in note-edit zone */
            if (ptV->eZone == HEX_ZONE_BAND_NOTE
            &&  ptV->ptAnnot != NULL)
            {
                int        iSec  = (int)(ptV->uiCursor / SA_SECTOR_SIZE);
                const char *szTy = (ptV->iSecCount > 0
                                    && iSec < ptV->iSecCount)
                                   ? sector_type_name(
                                       ptV->aeSecType[iSec])
                                   : "";
                image_annot_set_sector(ptV->ptAnnot, iSec,
                                       szTy, ptV->szBandNote);
                if (image_annot_save(ptV->ptAnnot,
                                     ptV->szJsonPath) == ST_NO_ERROR)
                    LOG_INFO("annotation saved for sec %d", iSec);
                ptV->iBandLastSec = -1; /* force re-sync next render */
            }
            gui_invalidate(ptV->hWnd);
        }
        /* -- [EDIT_HEX]79. CTRL+N: enter note-edit zone -- */
        else if (iLetter == 'N' || iLetter == 'n')
        {
            /* CTRL+N: enter note-edit zone for current sector */
            ptV->eZone       = HEX_ZONE_BAND_NOTE;
            ptV->iBandLastSec = -1; /* force sync to load note */
            ehex_band_sync(ptV);
            /* After sync, switch zone back to editing */
            ptV->eZone       = HEX_ZONE_BAND_NOTE;
            ptV->iBandNotePos = (int)strlen(ptV->szBandNote);
            gui_invalidate(ptV->hWnd);
        }
        return;
    }

    /* -- [EDIT_HEX]80. BAND_NOTE zone dispatch guard -- */
    /* --- BAND_NOTE zone: note text editing ----------------------- */
    if (ptV->eZone == HEX_ZONE_BAND_NOTE)
    {
        int iLen = (int)strlen(ptV->szBandNote);

        switch (eKey)
        {
        case GUI_KEY_LEFT:
            /* -- [EDIT_HEX]81. BAND_NOTE LEFT/RIGHT/HOME/END navigation -- */
            if (ptV->iBandNotePos > 0)
                ptV->iBandNotePos--;
            gui_invalidate(ptV->hWnd);
            return;

        case GUI_KEY_RIGHT:
            if (ptV->iBandNotePos < iLen)
                ptV->iBandNotePos++;
            gui_invalidate(ptV->hWnd);
            return;

        case GUI_KEY_HOME:
            ptV->iBandNotePos = 0;
            gui_invalidate(ptV->hWnd);
            return;

        case GUI_KEY_END:
            ptV->iBandNotePos = iLen;
            gui_invalidate(ptV->hWnd);
            return;

        /* -- [EDIT_HEX]82. BAND_NOTE BACKSPACE/DELETE edit -- */
        case GUI_KEY_BACKSPACE:
            if (ptV->iBandNotePos > 0)
            {
                int iPos = ptV->iBandNotePos - 1;
                memmove(ptV->szBandNote + iPos,
                        ptV->szBandNote + iPos + 1,
                        (size_t)(iLen - iPos));
                ptV->iBandNotePos = iPos;
            }
            gui_invalidate(ptV->hWnd);
            return;

        case GUI_KEY_DELETE:
            if (ptV->iBandNotePos < iLen)
            {
                int iPos = ptV->iBandNotePos;
                memmove(ptV->szBandNote + iPos,
                        ptV->szBandNote + iPos + 1,
                        (size_t)(iLen - iPos));
            }
            gui_invalidate(ptV->hWnd);
            return;

        /* -- [EDIT_HEX]83. BAND_NOTE ESC/TAB exit to HEX zone -- */
        case GUI_KEY_ESCAPE:
        case GUI_KEY_TAB:
            ptV->eZone   = HEX_ZONE_HEX;
            ptV->iNibble = 0;
            gui_invalidate(ptV->hWnd);
            return;

        /* -- [EDIT_HEX]84. BAND_NOTE default: printable char insert -- */
        default:
            if (eKey >= GUI_KEY_PRINTABLE
            &&  iLen < ANNOT_NOTE_MAX - 1)
            {
                int iPos = ptV->iBandNotePos;
                memmove(ptV->szBandNote + iPos + 1,
                        ptV->szBandNote + iPos,
                        (size_t)(iLen - iPos + 1));
                ptV->szBandNote[iPos] = cChar;
                ptV->iBandNotePos++;
            }
            gui_invalidate(ptV->hWnd);
            return;
        }
    }

    /* -- [EDIT_HEX]85. DISASM zone dispatch guard (read-only, UC10) -- */
    /* --- DISASM zone navigation (read-only) ----------------------- */
    if (ptV->eZone == HEX_ZONE_DISASM)
    {
        iCount = ptV->iDisasmCacheCount;
        iIdx   = ptV->iDisasmCursorIdx;

        switch (eKey)
        {
        case GUI_KEY_UP:
            /* -- [EDIT_HEX]86. DISASM UP/DOWN navigation (UC10) -- */
            if (iIdx > 0)
            {
                ptV->iDisasmCursorIdx = iIdx - 1;
                ptV->uiCursor =
                    (size_t)ptV->atDisasmCache[iIdx - 1].uiAddr;
                ptV->iNibble = 0;
                ehex_scroll_to_cursor(ptV);
                ehex_disasm_scroll_to_cursor(ptV);
            }
            gui_invalidate(ptV->hWnd);
            return;

        case GUI_KEY_DOWN:
            if (iIdx < iCount - 1)
            {
                ptV->iDisasmCursorIdx = iIdx + 1;
                ptV->uiCursor =
                    (size_t)ptV->atDisasmCache[iIdx + 1].uiAddr;
                ptV->iNibble = 0;
                ehex_scroll_to_cursor(ptV);
                ehex_disasm_scroll_to_cursor(ptV);
            }
            gui_invalidate(ptV->hWnd);
            return;

        /* -- [EDIT_HEX]87. DISASM PAGE_UP/PAGE_DOWN (UC10) -- */
        case GUI_KEY_PAGE_UP:
            {
                int iNew = iIdx - iVisRows;
                if (iNew < 0) iNew = 0;
                ptV->iDisasmCursorIdx = iNew;
                ptV->uiCursor =
                    (size_t)ptV->atDisasmCache[iNew].uiAddr;
                ptV->iNibble = 0;
                ehex_scroll_to_cursor(ptV);
                ehex_disasm_scroll_to_cursor(ptV);
                gui_invalidate(ptV->hWnd);
            }
            return;

        case GUI_KEY_PAGE_DOWN:
            {
                int iNew = iIdx + iVisRows;
                if (iNew >= iCount) iNew = iCount - 1;
                if (iNew < 0)       iNew = 0;
                ptV->iDisasmCursorIdx = iNew;
                ptV->uiCursor =
                    (size_t)ptV->atDisasmCache[iNew].uiAddr;
                ptV->iNibble = 0;
                ehex_scroll_to_cursor(ptV);
                ehex_disasm_scroll_to_cursor(ptV);
                gui_invalidate(ptV->hWnd);
            }
            return;

        /* -- [EDIT_HEX]88. DISASM HOME/END (UC10) -- */
        case GUI_KEY_HOME:
            if (iCount > 0)
            {
                ptV->iDisasmCursorIdx = 0;
                ptV->uiCursor =
                    (size_t)ptV->atDisasmCache[0].uiAddr;
                ptV->iNibble = 0;
                /* Full rebuild to reach file start */
                ehex_disasm_cache_update(ptV);
                ehex_scroll_to_cursor(ptV);
                gui_invalidate(ptV->hWnd);
            }
            return;

        case GUI_KEY_END:
            if (ptV->uiSize > 0)
            {
                ptV->uiCursor = ptV->uiSize - 1;
                ptV->iNibble  = 0;
                ehex_disasm_cache_update(ptV);
                ehex_scroll_to_cursor(ptV);
                gui_invalidate(ptV->hWnd);
            }
            return;

        /* -- [EDIT_HEX]89. DISASM TAB exit to HEX zone (UC10) -- */
        case GUI_KEY_TAB:
            ptV->eZone   = HEX_ZONE_HEX;
            ptV->iNibble = 0;
            gui_invalidate(ptV->hWnd);
            return;

        /* -- [EDIT_HEX]90. DISASM ESC close window (UC10) -- */
        case GUI_KEY_ESCAPE:
            if (ptV->bDirty)
                LOG_INFO("hex edit: closed '%s' with unsaved changes",
                         ptV->szPath);
            gui_request_close(ptV->hWnd);
            return;

        /* -- [EDIT_HEX]91. DISASM default: read-only no-op (UC10) -- */
        default:
            return; /* disasm zone is read-only */
        }
    }

    /* --- HEX / ASCII zone navigation ------------------------------ */
    switch (eKey)
    {
    case GUI_KEY_LEFT:
        /* -- [EDIT_HEX]92. HEX/ASCII LEFT (nibble step or byte step) -- */
        if (ptV->eZone == HEX_ZONE_HEX && ptV->iNibble == 1)
        {
            ptV->iNibble = 0;
        }
        else
        {
            if (ptV->uiCursor > 0) ptV->uiCursor--;
            ptV->iNibble = (ptV->eZone == HEX_ZONE_HEX) ? 1 : 0;
        }
        break;

    /* -- [EDIT_HEX]93. HEX/ASCII RIGHT (nibble step or byte step) -- */
    case GUI_KEY_RIGHT:
        if (ptV->eZone == HEX_ZONE_HEX && ptV->iNibble == 0)
        {
            ptV->iNibble = 1;
        }
        else
        {
            if (ptV->uiSize > 0
            &&  ptV->uiCursor < ptV->uiSize - 1)
                ptV->uiCursor++;
            ptV->iNibble = 0;
        }
        break;

    /* -- [EDIT_HEX]94. HEX/ASCII UP/DOWN row move -- */
    case GUI_KEY_UP:
        ehex_move(ptV, -EDIT_HEX_BYTES_PER_ROW);
        break;

    case GUI_KEY_DOWN:
        ehex_move(ptV, +EDIT_HEX_BYTES_PER_ROW);
        break;

    /* -- [EDIT_HEX]95. HEX/ASCII HOME (CTRL: file start / row start) -- */
    case GUI_KEY_HOME:
        if (bCtrl)
        {
            ptV->uiCursor = 0;
            ptV->iNibble  = 0;
        }
        else
        {
            uiRowStart = (ptV->uiCursor / EDIT_HEX_BYTES_PER_ROW)
                         * EDIT_HEX_BYTES_PER_ROW;
            ptV->uiCursor = uiRowStart;
            ptV->iNibble  = 0;
        }
        break;

    /* -- [EDIT_HEX]96. HEX/ASCII END (CTRL: file end / row end) -- */
    case GUI_KEY_END:
        if (bCtrl)
        {
            if (ptV->uiSize > 0)
                ptV->uiCursor = ptV->uiSize - 1;
            ptV->iNibble = (ptV->eZone == HEX_ZONE_HEX) ? 1 : 0;
        }
        else
        {
            uiRowStart = (ptV->uiCursor / EDIT_HEX_BYTES_PER_ROW)
                         * EDIT_HEX_BYTES_PER_ROW;
            uiRowEnd   = uiRowStart + EDIT_HEX_BYTES_PER_ROW - 1;
            if (uiRowEnd >= ptV->uiSize && ptV->uiSize > 0)
                uiRowEnd = ptV->uiSize - 1;
            ptV->uiCursor = uiRowEnd;
            ptV->iNibble  = (ptV->eZone == HEX_ZONE_HEX) ? 1 : 0;
        }
        break;

    /* -- [EDIT_HEX]97. HEX/ASCII PAGE_UP/PAGE_DOWN screen scroll -- */
    case GUI_KEY_PAGE_UP:
        ehex_move(ptV, -(iVisRows * EDIT_HEX_BYTES_PER_ROW));
        break;

    case GUI_KEY_PAGE_DOWN:
        ehex_move(ptV, +(iVisRows * EDIT_HEX_BYTES_PER_ROW));
        break;

    /* -- [EDIT_HEX]98. TAB cycle HEX -> ASCII -> DISASM (if shown)
     * -> HEX (UC10 for the DISASM leg) -- */
    case GUI_KEY_TAB:
        /* Cycle HEX → ASCII → DISASM (if visible) → HEX             */
        if (ptV->eZone == HEX_ZONE_HEX)
            ptV->eZone = HEX_ZONE_ASCII;
        else if (ptV->eZone == HEX_ZONE_ASCII && ptV->bShowDisasm)
            ptV->eZone = HEX_ZONE_DISASM;
        else
            ptV->eZone = HEX_ZONE_HEX;
        ptV->iNibble = 0;
        break;

    /* -- [EDIT_HEX]99. HEX/ASCII ESC close window -- */
    case GUI_KEY_ESCAPE:
        if (ptV->bDirty)
            LOG_INFO("hex edit: closed '%s' with unsaved changes",
                     ptV->szPath);
        gui_request_close(ptV->hWnd);
        return;

    default:
        /* -- [EDIT_HEX]100. default: unhandled navigation key guard -- */
        if (eKey < GUI_KEY_PRINTABLE) return;  /* unhandled nav key */

        /* -- [EDIT_HEX]101. default: empty-file guard (no editing) -- */
        /* --- Editing ---------------------------------------------- */
        if (ptV->uiSize == 0) return;

        /* -- [EDIT_HEX]102. default: HEX zone nibble edit -- */
        if (ptV->eZone == HEX_ZONE_HEX)
        {
            /* Accept 0-9 / A-F / a-f */
            int iNibVal = -1;
            if (cChar >= '0' && cChar <= '9')
                iNibVal = cChar - '0';
            else if (cChar >= 'A' && cChar <= 'F')
                iNibVal = 10 + cChar - 'A';
            else if (cChar >= 'a' && cChar <= 'f')
                iNibVal = 10 + cChar - 'a';
            if (iNibVal < 0) return;

            if (ptV->iNibble == 0)
                ptV->pData[ptV->uiCursor] =
                    (st_u8_t)((iNibVal << 4)
                              | (ptV->pData[ptV->uiCursor] & 0x0F));
            else
                ptV->pData[ptV->uiCursor] =
                    (st_u8_t)((ptV->pData[ptV->uiCursor] & 0xF0)
                              | iNibVal);

            ptV->bDirty = ST_TRUE;

            /* Advance: low nibble → next byte high nibble             */
            if (ptV->iNibble == 0)
            {
                ptV->iNibble = 1;
            }
            else
            {
                ptV->iNibble = 0;
                if (ptV->uiCursor < ptV->uiSize - 1)
                    ptV->uiCursor++;
            }
            /* Rebuild disasm after byte edit                          */
            if (ptV->bShowDisasm)
                ehex_disasm_cache_update(ptV);
        }
        /* -- [EDIT_HEX]103. default: ASCII zone byte edit -- */
        else /* HEX_ZONE_ASCII */
        {
            /* Accept printable ASCII (0x20–0x7E) */
            if (cChar < 0x20 || cChar > 0x7E) return;

            iCurCol = (int)(ptV->uiCursor % EDIT_HEX_BYTES_PER_ROW);
            ptV->pData[ptV->uiCursor] = (st_u8_t)cChar;
            ptV->bDirty = ST_TRUE;

            if (ptV->uiCursor < ptV->uiSize - 1)
                ptV->uiCursor++;
            (void)iCurCol;
            /* Rebuild disasm after byte edit                          */
            if (ptV->bShowDisasm)
                ehex_disasm_cache_update(ptV);
        }
        break;
    }

    /* -- [EDIT_HEX]104. end-of-handler: scroll + title + disasm sync
     * (UC10 branch) + invalidate -- */
    ehex_scroll_to_cursor(ptV);
    ehex_update_title(ptV);
    if (ptV->bShowDisasm)
        ehex_disasm_find_cursor(ptV);
    gui_invalidate(ptV->hWnd);
}

/* ------------------------------------------------------------------
 * Mouse click
 * ------------------------------------------------------------------ */

/*
 * ehex_handle_click() - dispatch a left-button click to the info band
 *                        (BPB/JSON label hit-test, note zone, UC24D)
 *                        or to hex/ASCII/disasm cursor positioning.
 *
 * Parameters:
 *   ptV [IN/OUT] : view whose cursor/zone/nibble state is updated
 *   iX  [IN]     : click X position in window pixels
 *   iY  [IN]     : click Y position in window pixels
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - ehex_event_callback() - run on GUI_EVT_MOUSE_DOWN (left button)
 *
 */
static void ehex_handle_click(edit_hex_view_t *ptV, int iX, int iY)
{
    int    iRow;
    int    iAbsRow;
    int    iCol;
    int    iRelX;
    size_t uiOffset;
    int    iPos;
    int    i;
    int    iBandH;
    int    iBandTop;
    int    iBandNoteY;
    int    iL;
    int    iLblW;

    /* -- [EDIT_HEX]105. no-metrics guard (iCellH/iCellW <= 0) -- */
    if (ptV->iCellH <= 0 || ptV->iCellW <= 0) return;

    /* -- [EDIT_HEX]106. band row1 click: BPB / JSON label hit-test
     * (P49) -- */
    /* Click in the info band (UC24C/UC24D) ----------------------------- */
    iBandH     = HEXED_BAND_ROWS * ptV->iCellH;
    iBandTop   = ptV->iWndHeight - iBandH;
    iBandNoteY = iBandTop + ptV->iCellH;
    if (ptV->iCellH > 0 && iY >= iBandTop)
    {
        if (iY < iBandNoteY)
        {
            /* Band row 1: check BPB / JSON label click (UC24D) */
            if (ptV->iBandLabelCount > 0 && ptV->iCellW > 0)
            {
                for (iL = 0; iL < ptV->iBandLabelCount; iL++)
                {
                    iLblW = (int)strlen(
                                ptV->aszBandLabelText[iL])
                            * ptV->iCellW;
                    if (iX >= ptV->aiBandLabelX[iL]
                    &&  iX <  ptV->aiBandLabelX[iL] + iLblW)
                    {
                        ehex_jump_to_lba(ptV,
                                          ptV->aiBandLabelLba[iL]);
                        return;
                    }
                }
            }
        }
        /* -- [EDIT_HEX]107. band row2 click: enter BAND_NOTE zone -- */
        else
        {
            /* Click on note row: enter BAND_NOTE zone */
            ptV->iBandLastSec = -1; /* force sync */
            ptV->eZone        = HEX_ZONE_HEX; /* allow sync */
            ehex_band_sync(ptV);
            ptV->eZone        = HEX_ZONE_BAND_NOTE;
            ptV->iBandNotePos = (int)strlen(ptV->szBandNote);
            gui_invalidate(ptV->hWnd);
        }
        /* -- [EDIT_HEX]108. band click early-return: no hex cursor
         * change -- */
        return; /* click in band → no hex cursor change */
    }

    iRow    = iY / ptV->iCellH;

    /* -- [EDIT_HEX]109. disasm panel click (UC10) -- */
    /* Click in disasm panel (UC10) */
    if (ptV->bShowDisasm && ptV->iDisasmX > 0 && iX >= ptV->iDisasmX)
    {
        int iAbsDisasm = ptV->iDisasmScrollRow + iRow;
        if (iAbsDisasm >= 0 && iAbsDisasm < ptV->iDisasmCacheCount)
        {
            ptV->iDisasmCursorIdx = iAbsDisasm;
            ptV->uiCursor =
                (size_t)ptV->atDisasmCache[iAbsDisasm].uiAddr;
            ptV->iNibble = 0;
            ptV->eZone   = HEX_ZONE_DISASM;
            ehex_scroll_to_cursor(ptV);
            gui_invalidate(ptV->hWnd);
        }
        return;
    }

    /* -- [EDIT_HEX]110. click-out-of-bounds guard (row beyond EOF) -- */
    iAbsRow = ptV->iScrollRow + iRow;
    if (iAbsRow >= ehex_row_count(ptV)) return;

    /* -- [EDIT_HEX]111. ASCII zone click -- */
    if (iX >= ptV->iAsciiX)
    {
        /* Click in ASCII zone */
        iCol = (iX - ptV->iAsciiX) / ptV->iCellW;
        if (iCol < 0) iCol = 0;
        if (iCol >= EDIT_HEX_BYTES_PER_ROW)
            iCol = EDIT_HEX_BYTES_PER_ROW - 1;
        uiOffset = (size_t)iAbsRow * EDIT_HEX_BYTES_PER_ROW
                 + (size_t)iCol;
        if (uiOffset >= ptV->uiSize && ptV->uiSize > 0)
            uiOffset = ptV->uiSize - 1;
        ptV->uiCursor = uiOffset;
        ptV->iNibble  = 0;
        ptV->eZone    = HEX_ZONE_ASCII;
    }
    /* -- [EDIT_HEX]112. HEX zone click: nibble hit-test loop -- */
    else if (iX >= ptV->iHexX)
    {
        /* Click in HEX zone: map char column → byte + nibble          */
        iRelX = (iX - ptV->iHexX) / ptV->iCellW;
        /* iRelX is a character offset within the hex string           */
        /* find which byte and nibble                                  */
        iCol = 0;
        for (i = 0; i < EDIT_HEX_BYTES_PER_ROW; i++)
        {
            iPos = i * 3 + (i >= 8 ? 1 : 0);
            if (iRelX >= iPos && iRelX < iPos + 2)
            {
                iCol = i;
                uiOffset = (size_t)iAbsRow * EDIT_HEX_BYTES_PER_ROW
                         + (size_t)iCol;
                if (uiOffset >= ptV->uiSize && ptV->uiSize > 0)
                    uiOffset = ptV->uiSize - 1;
                ptV->uiCursor = uiOffset;
                ptV->iNibble  = (iRelX == iPos) ? 0 : 1;
                ptV->eZone    = HEX_ZONE_HEX;
                if (ptV->bShowDisasm)
                    ehex_disasm_find_cursor(ptV);
                gui_invalidate(ptV->hWnd);
                return;
            }
        }
        /* -- [EDIT_HEX]113. HEX zone click: space-between-bytes
         * fallback -- */
        /* Click on a space between bytes: nearest byte                 */
        iCol = iRelX / 3;
        if (iCol >= EDIT_HEX_BYTES_PER_ROW)
            iCol = EDIT_HEX_BYTES_PER_ROW - 1;
        uiOffset = (size_t)iAbsRow * EDIT_HEX_BYTES_PER_ROW
                 + (size_t)iCol;
        if (uiOffset >= ptV->uiSize && ptV->uiSize > 0)
            uiOffset = ptV->uiSize - 1;
        ptV->uiCursor = uiOffset;
        ptV->iNibble  = 0;
        ptV->eZone    = HEX_ZONE_HEX;
    }

    /* -- [EDIT_HEX]114. end-of-click: disasm sync (UC10 branch) +
     * invalidate -- */
    if (ptV->bShowDisasm)
        ehex_disasm_find_cursor(ptV);
    gui_invalidate(ptV->hWnd);
}

/* ------------------------------------------------------------------
 * GUI event callback
 * ------------------------------------------------------------------ */

/*
 * ehex_event_callback() - dispatch PAINT/RESIZE/KEY_DOWN/MOUSE_DOWN/
 *                          SCROLL/CLOSE events to the helpers above.
 *
 * Parameters:
 *   hWnd    [IN] : native handle of the window the event was raised on
 *   ptEvent [IN] : the GUI event to dispatch
 *   pCtx    [IN] : opaque context pointer, the edit_hex_view_t passed
 *                  to gui_open_window()
 *
 * Returns:
 *   Void - None
 *
 * This helper is currently called by:
 * - not called directly by name: registered as gui_window_desc_t.
 *   pfnEvent in edit_hex_open() and invoked by the window thread for
 *   every GUI event
 *
 */
static void ehex_event_callback(gui_window_t  hWnd,
                                 gui_event_t  *ptEvent,
                                 void         *pCtx)
{
    edit_hex_view_t *ptV      = (edit_hex_view_t *)pCtx;
    int              iVisRows;
    int              iRowCount;

    if (ptV == NULL || ptEvent == NULL) return;

    switch (ptEvent->eType)
    {
    case GUI_EVT_PAINT:
        /* -- [EDIT_HEX]115. PAINT: lazy renderer create + layout +
         * initial disasm cache (UC10) -- */
        if (ptV->hRenderer == NULL)
        {
            renderer_create(hWnd, &ptV->hRenderer);
            if (ptV->hRenderer != NULL)
            {
                renderer_get_font_metrics(ptV->hRenderer,
                                          RENDERER_FONT_MONO,
                                          &ptV->iCellW,
                                          &ptV->iCellH);
                renderer_get_font_metrics_f(ptV->hRenderer,
                                          RENDERER_FONT_MONO,
                                          &ptV->fCellW,
                                          &ptV->fCellH);
                ehex_recalc_layout(ptV);
                /* Build initial disasm cache once cells are known     */
                if (ptV->bShowDisasm)
                    ehex_disasm_cache_update(ptV);
            }
        }
        /* -- [EDIT_HEX]116. PAINT: update title + render frame -- */
        if (ptV->hRenderer != NULL)
        {
            ehex_update_title(ptV);
            ehex_render(ptV);
        }
        break;

    /* -- [EDIT_HEX]117. RESIZE: delegate to gui_handle_resize_event() -- */
    case GUI_EVT_RESIZE:
        gui_handle_resize_event(hWnd, ptEvent,
                                 &ptV->iWndWidth, &ptV->iWndHeight,
                                 ptV->hRenderer);
        break;

    /* -- [EDIT_HEX]118. KEY_DOWN: dispatch to ehex_handle_key() -- */
    case GUI_EVT_KEY_DOWN:
        ehex_handle_key(ptV,
                         ptEvent->uData.tKey.eKey,
                         ptEvent->uData.tKey.cChar,
                         ptEvent->uData.tKey.uiMods);
        break;

    /* -- [EDIT_HEX]119. MOUSE_DOWN: left-button guard + dispatch to
     * ehex_handle_click() -- */
    case GUI_EVT_MOUSE_DOWN:
        if (ptEvent->uData.tMouse.eBtn == GUI_MOUSE_LEFT
        &&  ptV->iCellH > 0)
        {
            ehex_handle_click(ptV,
                               ptEvent->uData.tMouse.iX,
                               ptEvent->uData.tMouse.iY);
        }
        break;

    case GUI_EVT_SCROLL:
        /* -- [EDIT_HEX]120. SCROLL: disasm panel branch (UC10) -- */
        if (ptV->eZone == HEX_ZONE_DISASM && ptV->bShowDisasm)
        {
            /* Scroll disasm panel when cursor is in disasm zone       */
            ptV->iDisasmScrollRow -= ptEvent->uData.tScroll.iDelta;
            if (ptV->iDisasmScrollRow < 0)
                ptV->iDisasmScrollRow = 0;
            if (ptV->iDisasmCacheCount > 0
            &&  ptV->iDisasmScrollRow >= ptV->iDisasmCacheCount)
                ptV->iDisasmScrollRow = ptV->iDisasmCacheCount - 1;
        }
        else
        {
            /* -- [EDIT_HEX]121. SCROLL: hex panel branch -- */
            /* Scroll hex panel */
            iRowCount = ehex_row_count(ptV);
            iVisRows  = (ptV->iCellH > 0)
                        ? ptV->iWndHeight / ptV->iCellH : 1;
            ptV->iScrollRow -= ptEvent->uData.tScroll.iDelta;
            if (ptV->iScrollRow < 0) ptV->iScrollRow = 0;
            if (ptV->iScrollRow > iRowCount - 1)
                ptV->iScrollRow = iRowCount - 1;
            (void)iVisRows;
        }
        gui_invalidate(hWnd);
        break;

    /* -- [EDIT_HEX]122. CLOSE: destroy renderer -- */
    case GUI_EVT_CLOSE:
        if (ptV->hRenderer != NULL)
        {
            renderer_destroy(&ptV->hRenderer);
            ptV->hRenderer = NULL;
        }
        break;

    /* -- [EDIT_HEX]123. default: unhandled event type no-op -- */
    default:
        break;
    }
}

/* ------------------------------------------------------------------
 * Navigation helper (UC24D)
 * ------------------------------------------------------------------ */

/*
 * ehex_jump_to_lba() - move uiCursor to the first byte of sector iLba.
 *
 * Parameters:
 *   ptV  [IN/OUT] : view whose uiCursor is written
 *   iLba [IN]     : target sector index (LBA)
 *
 * Returns:
 *   Void - None (no-op if iLba < 0; clamped to the last valid sector
 *   if iLba is out of range)
 *
 * This helper is currently called by:
 * - ehex_handle_click() - run on a band label click (BPB/JSON labels,
 *   P49/UC24D)
 *
 */
static void ehex_jump_to_lba(edit_hex_view_t *ptV, int iLba)
{
    size_t uiTarget;
    int    iTotalSecs;

    /* -- [EDIT_HEX]124. negative LBA guard: no-op (P49) -- */
    if (iLba < 0) return;

    /* -- [EDIT_HEX]125. out-of-range target clamped to last sector
     * (P49) -- */
    uiTarget = (size_t)iLba * SA_SECTOR_SIZE;
    if (ptV->uiSize > 0 && uiTarget >= ptV->uiSize)
    {
        iTotalSecs = (int)(ptV->uiSize / SA_SECTOR_SIZE);
        uiTarget   = (iTotalSecs > 0)
                     ? (size_t)(iTotalSecs - 1) * SA_SECTOR_SIZE
                     : 0u;
    }
    /* -- [EDIT_HEX]126. set cursor+zone+scroll+disasm-sync (UC10
     * branch)+invalidate (P49) -- */
    ptV->uiCursor = uiTarget;
    ptV->iNibble  = 0;
    ptV->eZone    = HEX_ZONE_HEX;
    ehex_scroll_to_cursor(ptV);
    if (ptV->bShowDisasm)
        ehex_disasm_find_cursor(ptV);
    gui_invalidate(ptV->hWnd);
}

/* ------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------ */

st_error_t edit_hex_open(const char       *szPath,
                          edit_hex_view_t **pptView)
{
    edit_hex_view_t *ptV = NULL;
    gui_wnd_desc_t   tDesc;
    st_error_t       eRet = ST_ERROR;

    LOG_TRACE("szPath=%s pptView=%p",
              szPath ? szPath : "(null)", (void *)pptView);

    /* -- [EDIT_HEX]127. NULL params guard -- */
    if (szPath == NULL || pptView == NULL)
    {
        LOG_ERROR("NULL parameter: szPath=%p pptView=%p",
                  (void *)szPath,
                  (void *)pptView);
        return ST_ERROR;
    }

    *pptView = NULL;

    /* -- [EDIT_HEX]128. malloc() failure guard for the view struct -- */
    ptV = (edit_hex_view_t *)malloc(sizeof(*ptV));
    if (ptV == NULL)
    {
        LOG_ERROR("malloc failed for edit_hex_view_t");
        return ST_ERROR;
    }
    memset(ptV, 0, sizeof(*ptV));

    /* -- [EDIT_HEX]129. default field init (zone, BPB cache, band) -- */
    strncpy(ptV->szPath, szPath, ST_MAX_PATH - 1);
    ptV->szPath[ST_MAX_PATH - 1] = '\0';
    ptV->eZone        = HEX_ZONE_HEX;

    /* Initialise BPB cache and band state (UC24C) */
    ptV->iBpbFat1Lba  = -1;
    ptV->iBpbFat2Lba  = -1;
    ptV->iBpbRootLba  = -1;
    ptV->iBpbDataLba  = -1;
    ptV->iBandLastSec = -1;

    /* -- [EDIT_HEX]130. ehex_load() failure guard -- */
    if (ehex_load(ptV, szPath) != ST_NO_ERROR)
    {
        LOG_ERROR("failed to load '%s'", szPath);
        free(ptV);
        return ST_ERROR;
    }

    /* -- [EDIT_HEX]131. sector classification call (P46) -- */
    /* Classify sectors for tinting (UC24B) and BPB cache (UC24C) */
    ehex_classify_sectors(ptV);

    /* -- [EDIT_HEX]132. JSON annotation path derivation + load
     * (non-fatal, P47) -- */
    /* Load JSON annotation (UC24C); absent file is non-fatal */
    image_annot_json_path(szPath, ptV->szJsonPath,
                          sizeof(ptV->szJsonPath));
    if (image_annot_create(&ptV->ptAnnot) == ST_NO_ERROR)
    {
        const char *pBase = szPath;
        const char *p;
        for (p = szPath; *p; p++)
            if (*p == '/' || *p == '\\') pBase = p + 1;
        strncpy(ptV->ptAnnot->szFilename, pBase, ST_MAX_PATH - 1);
        image_annot_load(ptV->szJsonPath, ptV->ptAnnot); /* non-fatal */
    }

    /* -- [EDIT_HEX]133. disasm cache malloc() failure -> panel disabled
     * (UC10) -- */
    /* Allocate disasm cache (UC10) */
    ptV->atDisasmCache = (disasm_result_t *)malloc(
        sizeof(disasm_result_t) * EDIT_HEX_DISASM_CACHE_LINES);
    if (ptV->atDisasmCache == NULL)
    {
        LOG_ERROR("malloc failed for disasm cache (%zu bytes), "
                  "panel disabled",
                  sizeof(disasm_result_t) * EDIT_HEX_DISASM_CACHE_LINES);
        ptV->bShowDisasm = ST_FALSE;
    }
    /* -- [EDIT_HEX]134. disasm cache malloc() success -> panel enabled
     * (UC10) -- */
    else
    {
        ptV->bShowDisasm = ST_TRUE;
    }

    memset(&tDesc, 0, sizeof(tDesc));
    tDesc.szTitle  = "ST4Ever - Hex";
    tDesc.eType    = GUI_WND_EDIT_HEX;
    tDesc.pfnEvent = ehex_event_callback;
    tDesc.pUserCtx = ptV;
    tDesc.iWidth   = ptV->bShowDisasm
                     ? EDIT_HEX_WND_WIDTH_DISASM
                     : EDIT_HEX_WND_WIDTH_STD;
    tDesc.iHeight  = EDIT_HEX_WND_HEIGHT;

    /* -- [EDIT_HEX]135. gui_open_window() failure guard: full cleanup -- */
    if (gui_open_window(&tDesc, &ptV->hWnd) != ST_NO_ERROR)
    {
        LOG_ERROR("gui_open_window failed for '%s'", szPath);
        free(ptV->atDisasmCache);
        free(ptV->aeSecType);
        free(ptV->pData);
        free(ptV);
        return ST_ERROR;
    }

    /* -- [EDIT_HEX]136. success: assign *pptView + LOG_INFO -- */
    *pptView = ptV;
    eRet = ST_NO_ERROR;
    LOG_INFO("edit_hex opened '%s' (%zu bytes, disasm=%s)",
             szPath, ptV->uiSize,
             ptV->bShowDisasm ? "on" : "off");
    return eRet;
}

st_error_t edit_hex_close(edit_hex_view_t **pptView)
{
    edit_hex_view_t *ptV;

    LOG_TRACE("pptView=%p", (void *)pptView);

    /* -- [EDIT_HEX]137. NULL pptView guard -- */
    if (pptView == NULL)
    {
        LOG_ERROR("NULL parameter: pptView=%p", (void *)pptView);
        return ST_ERROR;
    }
    /* -- [EDIT_HEX]138. *pptView == NULL guard: idempotent no-op -- */
    if (*pptView == NULL) return ST_NO_ERROR;

    /* -- [EDIT_HEX]139. free all owned resources + LOG_INFO -- */
    ptV = *pptView;
    gui_close_window(ptV->hWnd);
    free(ptV->atDisasmCache);
    ptV->atDisasmCache = NULL;
    free(ptV->aeSecType);
    ptV->aeSecType = NULL;
    image_annot_destroy(&ptV->ptAnnot);
    free(ptV->pData);
    ptV->pData = NULL;
    free(ptV);
    *pptView = NULL;

    LOG_INFO("edit_hex view closed");
    return ST_NO_ERROR;
}

st_error_t edit_hex_set_cursor_pos(edit_hex_view_t *ptView,
                                    size_t           uiOffset)
{
    /* -- [EDIT_HEX]140. NULL ptView guard -- */
    if (ptView == NULL)
    {
        LOG_ERROR("NULL parameter: ptView=%p", (void *)ptView);
        return ST_ERROR;
    }
    /* -- [EDIT_HEX]141. clamp offset: zero-size / out-of-range (P49) -- */
    if (ptView->uiSize == 0u)
        uiOffset = 0u;
    else if (uiOffset >= ptView->uiSize)
        uiOffset = ptView->uiSize - 1u;
    /* -- [EDIT_HEX]142. set cursor+zone+scroll+disasm-sync (UC10
     * branch)+invalidate (P49) -- */
    ptView->uiCursor = uiOffset;
    ptView->iNibble  = 0;
    ptView->eZone    = HEX_ZONE_HEX;
    ehex_scroll_to_cursor(ptView);
    if (ptView->bShowDisasm)
        ehex_disasm_find_cursor(ptView);
    gui_invalidate(ptView->hWnd);
    return ST_NO_ERROR;
}
