#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <winspool.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/*
 * Clean-room x86/x64 replacement for the legacy OpenROAD text-printing DLL.
 *
 * OpenROAD 3GL mapping used by this interface:
 *   INTEGER -> 4-byte C integer (LONG)
 *   VARCHAR -> null-terminated char pointer
 */

static HDC g_printer_dc = NULL;
static HFONT g_font = NULL;
static HGDIOBJ g_previous_font = NULL;
static LONG g_current_row = 0;
static LONG g_current_page = 0;
static int g_char_width = 1;
static int g_line_height = 1;
static int g_left_margin = 0;
static int g_top_margin = 0;
static int g_rows_per_page = 1;
static BOOL g_document_started = FALSE;
static BOOL g_page_started = FALSE;
static WCHAR g_document_name[128] = L"OpenROAD 12 Reports";
static WCHAR g_font_name[LF_FACESIZE] = L"Courier New";
static LONG g_font_point_size = 10;
static LONG g_font_weight = FW_NORMAL;
static BOOL g_font_italic = FALSE;
static LONG g_left_margin_hundredths = 50;
static LONG g_top_margin_hundredths = 50;
static BOOL g_show_print_dialog = TRUE;
static LONG g_print_copies = 1;
static BOOL g_print_collate = FALSE;
static LONG g_print_orientation = 0;
static LONG g_print_paper_size = 0;
static LONG g_print_duplex = 0;
static LONG g_print_color = 0;
static LONG g_print_quality = 0;
static BOOL g_auto_page_break = TRUE;
static LONG g_auto_page_break_min_row = 20;
static BOOL g_pdf_enabled = FALSE;
static WCHAR g_pdf_output_path[1024] = L"";
static const WCHAR g_pdf_printer_name[] = L"Microsoft Print to PDF";

static BOOL copy_ansi_to_wide(
    const char *source,
    WCHAR *destination,
    int destination_chars)
{
    int required_chars;

    if (source == NULL || source[0] == '\0' || destination == NULL ||
        destination_chars <= 0) {
        return FALSE;
    }

    required_chars = MultiByteToWideChar(CP_ACP, 0, source, -1, NULL, 0);
    if (required_chars <= 0 || required_chars > destination_chars) {
        return FALSE;
    }

    return MultiByteToWideChar(
               CP_ACP,
               0,
               source,
               -1,
               destination,
               destination_chars) > 0;
}

static BOOL environment_equals(const char *name, const char *expected)
{
    char value[64];
    DWORD length;

    length = GetEnvironmentVariableA(name, value, (DWORD)sizeof(value));
    if (length == 0 || length >= sizeof(value)) {
        return FALSE;
    }

    return _stricmp(value, expected) == 0;
}

static void free_print_dialog_handles(PRINTDLGW *dialog)
{
    if (dialog->hDevMode != NULL) {
        GlobalFree(dialog->hDevMode);
        dialog->hDevMode = NULL;
    }
    if (dialog->hDevNames != NULL) {
        GlobalFree(dialog->hDevNames);
        dialog->hDevNames = NULL;
    }
}

static BOOL apply_device_settings(HGLOBAL device_mode_handle)
{
    DEVMODEW *device_mode;

    if (device_mode_handle == NULL) {
        return FALSE;
    }

    device_mode = (DEVMODEW *)GlobalLock(device_mode_handle);
    if (device_mode == NULL) {
        return FALSE;
    }

    device_mode->dmFields |= DM_COPIES | DM_COLLATE;
    device_mode->dmCopies = (short)g_print_copies;
    device_mode->dmCollate =
        g_print_collate ? DMCOLLATE_TRUE : DMCOLLATE_FALSE;

    if (g_print_orientation != 0) {
        device_mode->dmFields |= DM_ORIENTATION;
        device_mode->dmOrientation = (short)g_print_orientation;
    }
    if (g_print_paper_size != 0) {
        device_mode->dmFields |= DM_PAPERSIZE;
        device_mode->dmPaperSize = (short)g_print_paper_size;
    }
    if (g_print_duplex != 0) {
        device_mode->dmFields |= DM_DUPLEX;
        device_mode->dmDuplex = (short)g_print_duplex;
    }
    if (g_print_color != 0) {
        device_mode->dmFields |= DM_COLOR;
        device_mode->dmColor = (short)g_print_color;
    }
    if (g_print_quality != 0) {
        device_mode->dmFields |= DM_PRINTQUALITY;
        device_mode->dmPrintQuality = (short)g_print_quality;
    }

    GlobalUnlock(device_mode_handle);
    return TRUE;
}

static HDC create_printer_dc(PRINTDLGW *dialog)
{
    DEVNAMES *device_names;
    DEVMODEW *device_mode;
    WCHAR *names_base;
    const WCHAR *driver_name;
    const WCHAR *device_name;
    const WCHAR *output_name;
    HDC printer_dc;

    if (dialog->hDevNames == NULL || dialog->hDevMode == NULL) {
        return NULL;
    }

    device_names = (DEVNAMES *)GlobalLock(dialog->hDevNames);
    device_mode = (DEVMODEW *)GlobalLock(dialog->hDevMode);
    if (device_names == NULL || device_mode == NULL) {
        if (device_names != NULL) {
            GlobalUnlock(dialog->hDevNames);
        }
        if (device_mode != NULL) {
            GlobalUnlock(dialog->hDevMode);
        }
        return NULL;
    }

    names_base = (WCHAR *)device_names;
    driver_name = names_base + device_names->wDriverOffset;
    device_name = names_base + device_names->wDeviceOffset;
    output_name = names_base + device_names->wOutputOffset;

    printer_dc = CreateDCW(
        driver_name,
        device_name,
        output_name[0] != L'\0' ? output_name : NULL,
        device_mode);

    GlobalUnlock(dialog->hDevMode);
    GlobalUnlock(dialog->hDevNames);
    return printer_dc;
}

static HDC create_named_printer_dc(const WCHAR *printer_name)
{
    HANDLE printer_handle = NULL;
    LONG mode_size;
    HGLOBAL device_mode_handle = NULL;
    DEVMODEW *device_mode = NULL;
    HDC printer_dc = NULL;

    if (printer_name == NULL || printer_name[0] == L'\0' ||
        !OpenPrinterW((LPWSTR)printer_name, &printer_handle, NULL)) {
        return NULL;
    }

    mode_size = DocumentPropertiesW(
        NULL, printer_handle, (LPWSTR)printer_name, NULL, NULL, 0);
    if (mode_size <= 0) {
        ClosePrinter(printer_handle);
        return NULL;
    }

    device_mode_handle = GlobalAlloc(GHND, (SIZE_T)mode_size);
    if (device_mode_handle == NULL) {
        ClosePrinter(printer_handle);
        return NULL;
    }

    device_mode = (DEVMODEW *)GlobalLock(device_mode_handle);
    if (device_mode == NULL) {
        GlobalFree(device_mode_handle);
        ClosePrinter(printer_handle);
        return NULL;
    }

    if (DocumentPropertiesW(
            NULL,
            printer_handle,
            (LPWSTR)printer_name,
            device_mode,
            NULL,
            DM_OUT_BUFFER) != IDOK) {
        GlobalUnlock(device_mode_handle);
        GlobalFree(device_mode_handle);
        ClosePrinter(printer_handle);
        return NULL;
    }
    GlobalUnlock(device_mode_handle);

    if (apply_device_settings(device_mode_handle)) {
        device_mode = (DEVMODEW *)GlobalLock(device_mode_handle);
        if (device_mode != NULL) {
            printer_dc = CreateDCW(
                L"WINSPOOL", printer_name, NULL, device_mode);
            GlobalUnlock(device_mode_handle);
        }
    }

    GlobalFree(device_mode_handle);
    ClosePrinter(printer_handle);
    return printer_dc;
}

static BOOL set_pdf_output_wide(const WCHAR *path)
{
    WCHAR full_path[ARRAYSIZE(g_pdf_output_path)];
    WCHAR *file_part = NULL;
    const WCHAR *extension;
    DWORD length;

    if (path == NULL || path[0] == L'\0') {
        return FALSE;
    }

    length = GetFullPathNameW(
        path, (DWORD)ARRAYSIZE(full_path), full_path, &file_part);
    if (length == 0 || length >= ARRAYSIZE(full_path) ||
        file_part == NULL || file_part[0] == L'\0') {
        return FALSE;
    }

    extension = wcsrchr(file_part, L'.');
    if (extension == NULL || _wcsicmp(extension, L".pdf") != 0) {
        return FALSE;
    }

    lstrcpynW(
        g_pdf_output_path,
        full_path,
        (int)ARRAYSIZE(g_pdf_output_path));
    g_pdf_enabled = TRUE;
    return TRUE;
}

static void clear_pdf_output(void)
{
    g_pdf_enabled = FALSE;
    g_pdf_output_path[0] = L'\0';
}

static void reset_state(void)
{
    g_printer_dc = NULL;
    g_font = NULL;
    g_previous_font = NULL;
    g_current_row = 0;
    g_current_page = 0;
    g_char_width = 1;
    g_line_height = 1;
    g_left_margin = 0;
    g_top_margin = 0;
    g_rows_per_page = 1;
    g_document_started = FALSE;
    g_page_started = FALSE;
}

static void close_job(BOOL abort_job)
{
    if (g_printer_dc != NULL) {
        if (abort_job && g_document_started) {
            AbortDoc(g_printer_dc);
            g_page_started = FALSE;
            g_document_started = FALSE;
        } else {
            if (g_page_started) {
                EndPage(g_printer_dc);
                g_page_started = FALSE;
            }
            if (g_document_started) {
                EndDoc(g_printer_dc);
                g_document_started = FALSE;
            }
        }

        if (g_previous_font != NULL) {
            SelectObject(g_printer_dc, g_previous_font);
            g_previous_font = NULL;
        }
        if (g_font != NULL) {
            DeleteObject(g_font);
            g_font = NULL;
        }

        DeleteDC(g_printer_dc);
    }

    reset_state();
}

static BOOL apply_current_font(void)
{
    LOGFONTW description;
    TEXTMETRICW metrics;
    int dpi_y;

    if (g_printer_dc == NULL) {
        return FALSE;
    }

    ZeroMemory(&description, sizeof(description));
    dpi_y = GetDeviceCaps(g_printer_dc, LOGPIXELSY);
    description.lfHeight = -MulDiv((int)g_font_point_size, dpi_y, 72);
    description.lfWeight = g_font_weight;
    description.lfItalic = g_font_italic ? 1 : 0;
    description.lfCharSet = DEFAULT_CHARSET;
    description.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    lstrcpynW(description.lfFaceName, g_font_name, LF_FACESIZE);

    if (g_previous_font != NULL) {
        SelectObject(g_printer_dc, g_previous_font);
        g_previous_font = NULL;
    }
    if (g_font != NULL) {
        DeleteObject(g_font);
        g_font = NULL;
    }

    g_font = CreateFontIndirectW(&description);
    if (g_font == NULL) {
        return FALSE;
    }

    g_previous_font = SelectObject(g_printer_dc, g_font);
    if (g_previous_font == NULL || g_previous_font == HGDI_ERROR) {
        DeleteObject(g_font);
        g_font = NULL;
        g_previous_font = NULL;
        return FALSE;
    }

    if (!GetTextMetricsW(g_printer_dc, &metrics)) {
        return FALSE;
    }

    g_char_width = metrics.tmAveCharWidth > 0 ? metrics.tmAveCharWidth : 1;
    g_line_height = metrics.tmHeight + metrics.tmExternalLeading;
    if (g_line_height <= 0) {
        g_line_height = 1;
    }

    g_rows_per_page =
        (GetDeviceCaps(g_printer_dc, VERTRES) - (2 * g_top_margin)) /
        g_line_height;
    if (g_rows_per_page <= 0) {
        g_rows_per_page = 1;
    }

    SetBkMode(g_printer_dc, TRANSPARENT);
    SetTextColor(g_printer_dc, RGB(0, 0, 0));
    return TRUE;
}

static BOOL begin_requested_page(LONG page_number)
{
    while (g_current_page < page_number) {
        if (g_page_started && EndPage(g_printer_dc) <= 0) {
            return FALSE;
        }
        g_page_started = FALSE;

        if (StartPage(g_printer_dc) <= 0) {
            return FALSE;
        }
        g_page_started = TRUE;
        ++g_current_page;

        if (g_font != NULL) {
            SelectObject(g_printer_dc, g_font);
        }
        SetBkMode(g_printer_dc, TRANSPARENT);
        SetTextColor(g_printer_dc, RGB(0, 0, 0));
    }

    return TRUE;
}

static void apply_margin_settings(void)
{
    if (g_printer_dc == NULL) {
        return;
    }

    g_left_margin = MulDiv(
        GetDeviceCaps(g_printer_dc, LOGPIXELSX),
        (int)g_left_margin_hundredths,
        100);
    g_top_margin = MulDiv(
        GetDeviceCaps(g_printer_dc, LOGPIXELSY),
        (int)g_top_margin_hundredths,
        100);
}

/* SetPrintDialogMode(INTEGER show_dialog) -> INTEGER status */
__declspec(dllexport) LONG __cdecl SetPrintDialogMode(LONG show_dialog)
{
    if (g_document_started || (show_dialog != 0 && show_dialog != 1)) {
        return -1;
    }

    g_show_print_dialog = show_dialog != 0;
    return 0;
}

/* SetPrintCopies(INTEGER copies, INTEGER collate) -> INTEGER status */
__declspec(dllexport) LONG __cdecl SetPrintCopies(LONG copies, LONG collate)
{
    if (g_document_started || copies < 1 || copies > 999 ||
        (collate != 0 && collate != 1)) {
        return -1;
    }

    g_print_copies = copies;
    g_print_collate = collate != 0;
    return 0;
}

/*
 * SetPrintPageSetup(INTEGER orientation, INTEGER paper, INTEGER duplex)
 * Zero means use the printer default.
 */
__declspec(dllexport) LONG __cdecl SetPrintPageSetup(
    LONG orientation,
    LONG paper_size,
    LONG duplex)
{
    if (g_document_started ||
        (orientation != 0 && orientation != DMORIENT_PORTRAIT &&
         orientation != DMORIENT_LANDSCAPE) ||
        (paper_size != 0 &&
         (paper_size < DMPAPER_FIRST || paper_size > DMPAPER_LAST)) ||
        (duplex < 0 || duplex > DMDUP_HORIZONTAL)) {
        return -1;
    }

    g_print_orientation = orientation;
    g_print_paper_size = paper_size;
    g_print_duplex = duplex;
    return 0;
}

/*
 * SetPrintOutput(INTEGER color, INTEGER quality) -> INTEGER status
 * Color: 0 default, 1 monochrome, 2 color.
 * Quality: 0 default, -1 draft, -2 low, -3 medium, -4 high, or DPI.
 */
__declspec(dllexport) LONG __cdecl SetPrintOutput(LONG color, LONG quality)
{
    BOOL valid_quality;

    valid_quality = quality == 0 ||
        (quality >= DMRES_HIGH && quality <= DMRES_DRAFT) ||
        (quality >= 72 && quality <= 2400);

    if (g_document_started || color < 0 || color > DMCOLOR_COLOR ||
        !valid_quality) {
        return -1;
    }

    g_print_color = color;
    g_print_quality = quality;
    return 0;
}

/* GetPrintStatus() -> 0 idle, 1 active */
__declspec(dllexport) LONG __cdecl GetPrintStatus(void)
{
    return g_document_started ? 1 : 0;
}

/* GetRowsPerPage() -> INTEGER count, or -1 before StartPrint */
__declspec(dllexport) LONG __cdecl GetRowsPerPage(void)
{
    return g_document_started ? (LONG)g_rows_per_page : -1;
}

/* GetColumnsPerPage() -> INTEGER count, or -1 before StartPrint */
__declspec(dllexport) LONG __cdecl GetColumnsPerPage(void)
{
    int printable_width;

    if (!g_document_started || g_printer_dc == NULL || g_char_width <= 0) {
        return -1;
    }

    printable_width =
        GetDeviceCaps(g_printer_dc, HORZRES) - (2 * g_left_margin);
    return printable_width > 0 ? (LONG)(printable_width / g_char_width) : 0;
}

/*
 * SetAutoPageBreak(INTEGER enabled, INTEGER minimum_previous_row)
 * Enables legacy behavior where PrintXY detects a row reset to 0 or 1.
 */
__declspec(dllexport) LONG __cdecl SetAutoPageBreak(
    LONG enabled,
    LONG minimum_previous_row)
{
    if (g_document_started || (enabled != 0 && enabled != 1) ||
        minimum_previous_row < 2 || minimum_previous_row > 1000) {
        return -1;
    }

    g_auto_page_break = enabled != 0;
    g_auto_page_break_min_row = minimum_previous_row;
    return 0;
}

/* SetPdfOutput(VARCHAR path) -> INTEGER status. Call before StartPrint. */
__declspec(dllexport) LONG __cdecl SetPdfOutput(const char *path)
{
    WCHAR converted_path[ARRAYSIZE(g_pdf_output_path)];

    if (g_document_started) {
        return -1;
    }

    clear_pdf_output();
    if (!copy_ansi_to_wide(
            path, converted_path, (int)ARRAYSIZE(converted_path)) ||
        !set_pdf_output_wide(converted_path)) {
        return -1;
    }

    return 0;
}

/* ClearPdfOutput() -> INTEGER status. */
__declspec(dllexport) LONG __cdecl ClearPdfOutput(void)
{
    if (g_document_started) {
        return -1;
    }

    clear_pdf_output();
    return 0;
}

/* GetPdfMode() -> 0 normal printer mode, 1 direct PDF mode. */
__declspec(dllexport) LONG __cdecl GetPdfMode(void)
{
    return g_pdf_enabled ? 1 : 0;
}

/* IsPdfPrinterAvailable() -> 1 if Microsoft Print to PDF is installed. */
__declspec(dllexport) LONG __cdecl IsPdfPrinterAvailable(void)
{
    HDC printer_dc;

    if (g_document_started) {
        return -1;
    }

    printer_dc = create_named_printer_dc(g_pdf_printer_name);
    if (printer_dc == NULL) {
        return 0;
    }

    DeleteDC(printer_dc);
    return 1;
}

__declspec(dllexport) LONG __cdecl StartPrint(void)
{
    PRINTDLGW dialog;
    DOCINFOW document;
    BOOL show_dialog;

    if (g_printer_dc != NULL) {
        close_job(TRUE);
    }

    if (g_pdf_enabled) {
        g_printer_dc = create_named_printer_dc(g_pdf_printer_name);
        if (g_printer_dc == NULL) {
            reset_state();
            return -1;
        }
    } else {
        ZeroMemory(&dialog, sizeof(dialog));
        dialog.lStructSize = sizeof(dialog);
        dialog.Flags = PD_RETURNDEFAULT;

        if (!PrintDlgW(&dialog) || !apply_device_settings(dialog.hDevMode)) {
            free_print_dialog_handles(&dialog);
            reset_state();
            return -1;
        }

        /* OPENROAD_PRINT_MODE applies to both builds; PRINT64_MODE is kept as an alias. */
        show_dialog = g_show_print_dialog &&
            !environment_equals("OPENROAD_PRINT_MODE", "default") &&
            !environment_equals("PRINT64_MODE", "default");

        if (show_dialog) {
            dialog.hwndOwner = GetActiveWindow();
            dialog.Flags = PD_RETURNDC | PD_NOSELECTION | PD_NOPAGENUMS |
                           PD_USEDEVMODECOPIESANDCOLLATE;
            if (g_print_collate) {
                dialog.Flags |= PD_COLLATE;
            }
            dialog.nCopies = (WORD)g_print_copies;

            if (!PrintDlgW(&dialog) || dialog.hDC == NULL) {
                free_print_dialog_handles(&dialog);
                reset_state();
                return -1;
            }
            g_printer_dc = dialog.hDC;
        } else {
            g_printer_dc = create_printer_dc(&dialog);
            if (g_printer_dc == NULL) {
                free_print_dialog_handles(&dialog);
                reset_state();
                return -1;
            }
        }
        free_print_dialog_handles(&dialog);
    }

    ZeroMemory(&document, sizeof(document));
    document.cbSize = sizeof(document);
    document.lpszDocName = g_document_name;
    document.lpszOutput = g_pdf_enabled ? g_pdf_output_path : NULL;

    if (StartDocW(g_printer_dc, &document) <= 0) {
        close_job(TRUE);
        return -1;
    }
    g_document_started = TRUE;

    if (StartPage(g_printer_dc) <= 0) {
        close_job(TRUE);
        return -1;
    }
    g_page_started = TRUE;

    apply_margin_settings();

    if (!apply_current_font()) {
        close_job(TRUE);
        return -1;
    }

    g_current_row = 0;
    g_current_page = 0;
    return g_current_row;
}

/* StartPdfPrint() -> starting row, or -1 if cancelled/unavailable. */
__declspec(dllexport) LONG __cdecl StartPdfPrint(void)
{
    OPENFILENAMEW dialog;
    WCHAR output_path[ARRAYSIZE(g_pdf_output_path)] =
        L"OpenROAD 12 Reports.pdf";
    HDC test_dc;
    LONG result;

    if (g_document_started) {
        return -1;
    }

    clear_pdf_output();

    test_dc = create_named_printer_dc(g_pdf_printer_name);
    if (test_dc == NULL) {
        return -1;
    }
    DeleteDC(test_dc);

    ZeroMemory(&dialog, sizeof(dialog));
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetActiveWindow();
    dialog.lpstrFilter =
        L"PDF files (*.pdf)\0*.pdf\0All files (*.*)\0*.*\0\0";
    dialog.lpstrFile = output_path;
    dialog.nMaxFile = (DWORD)ARRAYSIZE(output_path);
    dialog.lpstrDefExt = L"pdf";
    dialog.lpstrTitle = L"Save OpenROAD report as PDF";
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (!GetSaveFileNameW(&dialog) || !set_pdf_output_wide(output_path)) {
        return -1;
    }

    result = StartPrint();
    if (result < 0) {
        clear_pdf_output();
    }
    return result;
}

__declspec(dllexport) LONG __cdecl NormalFont(void)
{
    lstrcpynW(g_font_name, L"Courier New", LF_FACESIZE);
    g_font_point_size = 10;
    g_font_weight = FW_NORMAL;
    g_font_italic = FALSE;

    if (g_printer_dc != NULL && !apply_current_font()) {
        return -1;
    }
    return g_current_row;
}

/* SmallFont() -> INTEGER current row; compact 7-point font for 120 columns. */
__declspec(dllexport) LONG __cdecl SmallFont(void)
{
    lstrcpynW(g_font_name, L"Courier New", LF_FACESIZE);
    g_font_point_size = 7;
    g_font_weight = FW_NORMAL;
    g_font_italic = FALSE;

    if (g_printer_dc != NULL && !apply_current_font()) {
        return -1;
    }
    return g_current_row;
}

/* NormalBold() -> INTEGER current row; legacy 10-point bold font. */
__declspec(dllexport) LONG __cdecl NormalBold(void)
{
    lstrcpynW(g_font_name, L"Courier New", LF_FACESIZE);
    g_font_point_size = 10;
    g_font_weight = FW_BOLD;
    g_font_italic = FALSE;

    if (g_printer_dc != NULL && !apply_current_font()) {
        return -1;
    }
    return g_current_row;
}

/* SmallBold() -> INTEGER current row; legacy 7-point bold font. */
__declspec(dllexport) LONG __cdecl SmallBold(void)
{
    lstrcpynW(g_font_name, L"Courier New", LF_FACESIZE);
    g_font_point_size = 7;
    g_font_weight = FW_BOLD;
    g_font_italic = FALSE;

    if (g_printer_dc != NULL && !apply_current_font()) {
        return -1;
    }
    return g_current_row;
}

/* SetPrintDocumentName(VARCHAR name) -> INTEGER status */
__declspec(dllexport) LONG __cdecl SetPrintDocumentName(const char *name)
{
    WCHAR converted_name[128];

    if (g_document_started ||
        !copy_ansi_to_wide(
            name, converted_name, (int)ARRAYSIZE(converted_name))) {
        return -1;
    }

    lstrcpynW(
        g_document_name, converted_name, (int)ARRAYSIZE(g_document_name));
    return 0;
}

/*
 * SetPrintFont(VARCHAR name, INTEGER points, INTEGER bold, INTEGER italic)
 * -> INTEGER current row
 */
__declspec(dllexport) LONG __cdecl SetPrintFont(
    const char *name,
    LONG point_size,
    LONG bold,
    LONG italic)
{
    WCHAR converted_name[LF_FACESIZE];

    if (point_size < 4 || point_size > 72 ||
        !copy_ansi_to_wide(
            name, converted_name, (int)ARRAYSIZE(converted_name))) {
        return -1;
    }

    lstrcpynW(g_font_name, converted_name, LF_FACESIZE);
    g_font_point_size = point_size;
    g_font_weight = bold != 0 ? FW_BOLD : FW_NORMAL;
    g_font_italic = italic != 0;

    if (g_printer_dc != NULL && !apply_current_font()) {
        return -1;
    }
    return g_current_row;
}

/* BoldFont() -> INTEGER current row */
__declspec(dllexport) LONG __cdecl BoldFont(void)
{
    g_font_weight = FW_BOLD;
    if (g_printer_dc != NULL && !apply_current_font()) {
        return -1;
    }
    return g_current_row;
}

/* SetPrintMargins(INTEGER left, INTEGER top), values are hundredths of an inch. */
__declspec(dllexport) LONG __cdecl SetPrintMargins(LONG left, LONG top)
{
    if (left < 0 || left > 500 || top < 0 || top > 500) {
        return -1;
    }

    g_left_margin_hundredths = left;
    g_top_margin_hundredths = top;

    if (g_printer_dc != NULL) {
        apply_margin_settings();
        if (!apply_current_font()) {
            return -1;
        }
    }
    return g_current_row;
}

/* NewPage() -> INTEGER row reset to zero */
__declspec(dllexport) LONG __cdecl NewPage(void)
{
    if (g_printer_dc == NULL || !g_document_started || !g_page_started) {
        return -1;
    }

    if (EndPage(g_printer_dc) <= 0) {
        close_job(TRUE);
        return -1;
    }
    g_page_started = FALSE;

    if (StartPage(g_printer_dc) <= 0) {
        close_job(TRUE);
        return -1;
    }
    g_page_started = TRUE;
    g_current_page = 0;
    g_current_row = 0;

    if (g_font != NULL) {
        SelectObject(g_printer_dc, g_font);
    }
    SetBkMode(g_printer_dc, TRANSPARENT);
    SetTextColor(g_printer_dc, RGB(0, 0, 0));
    return g_current_row;
}

/* NextPage() -> INTEGER row reset to zero; legacy alias for NewPage. */
__declspec(dllexport) LONG __cdecl NextPage(void)
{
    return NewPage();
}

/* PrintLine(INTEGER row, INTEGER column, INTEGER length) -> INTEGER row */
__declspec(dllexport) LONG __cdecl PrintLine(
    LONG row,
    LONG column,
    LONG length)
{
    LONG target_page;
    LONG row_on_page;
    int x;
    int y;
    HPEN pen;
    HGDIOBJ previous_pen;
    BOOL moved;
    BOOL drawn;

    if (g_printer_dc == NULL || !g_document_started || !g_page_started ||
        length <= 0 || length > 1000) {
        return -1;
    }

    if (row < 0) {
        row = 0;
    }
    if (column < 1) {
        column = 1;
    }

    target_page = row / g_rows_per_page;
    row_on_page = row % g_rows_per_page;
    if (!begin_requested_page(target_page)) {
        close_job(TRUE);
        return -1;
    }

    x = g_left_margin + ((int)column - 1) * g_char_width;
    y = g_top_margin + (int)row_on_page * g_line_height +
        (g_line_height / 2);

    pen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
    if (pen == NULL) {
        return -1;
    }

    previous_pen = SelectObject(g_printer_dc, pen);
    if (previous_pen == NULL || previous_pen == HGDI_ERROR) {
        DeleteObject(pen);
        return -1;
    }

    moved = MoveToEx(g_printer_dc, x, y, NULL);
    drawn = moved && LineTo(g_printer_dc, x + ((int)length * g_char_width), y);
    SelectObject(g_printer_dc, previous_pen);
    DeleteObject(pen);

    if (!drawn) {
        return -1;
    }

    g_current_row = row;
    return row;
}

/* CancelPrint() -> INTEGER status */
__declspec(dllexport) LONG __cdecl CancelPrint(void)
{
    if (g_printer_dc == NULL || !g_document_started) {
        return -1;
    }

    close_job(TRUE);
    clear_pdf_output();
    return 0;
}

__declspec(dllexport) LONG __cdecl PrintXY(LONG row, LONG column, const char *text)
{
    int required_chars;
    WCHAR *wide_text;
    int x;
    int y;
    LONG target_page;
    LONG row_on_page;
    BOOL printed;

    if (g_printer_dc == NULL || !g_document_started || !g_page_started ||
        text == NULL) {
        return -1;
    }

    if (row < 0) {
        row = 0;
    }
    if (column < 1) {
        column = 1;
    }

    /*
     * The legacy OpenROAD reports signal a new physical page by resetting
     * prow from a lower-page row back to 0 or 1. Preserve that contract while
     * avoiding false breaks during normal same-row, multi-column printing.
     */
    if (g_auto_page_break && row <= 1 &&
        g_current_row >= g_auto_page_break_min_row) {
        if (NextPage() < 0) {
            return -1;
        }
    }

    target_page = row / g_rows_per_page;
    row_on_page = row % g_rows_per_page;
    if (!begin_requested_page(target_page)) {
        close_job(TRUE);
        return -1;
    }

    required_chars = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
    if (required_chars <= 0) {
        return -1;
    }

    wide_text = (WCHAR *)HeapAlloc(
        GetProcessHeap(), 0, (SIZE_T)required_chars * sizeof(WCHAR));
    if (wide_text == NULL) {
        return -1;
    }

    if (MultiByteToWideChar(CP_ACP, 0, text, -1, wide_text, required_chars) <= 0) {
        HeapFree(GetProcessHeap(), 0, wide_text);
        return -1;
    }

    x = g_left_margin + ((int)column - 1) * g_char_width;
    y = g_top_margin + (int)row_on_page * g_line_height;
    printed = TextOutW(g_printer_dc, x, y, wide_text, required_chars - 1);
    HeapFree(GetProcessHeap(), 0, wide_text);

    if (!printed) {
        return -1;
    }

    g_current_row = row;
    return row;
}

__declspec(dllexport) LONG __cdecl EndPrint(void)
{
    LONG last_row = g_current_row;
    BOOL success = TRUE;
    BOOL pdf_job = g_pdf_enabled;

    if (g_printer_dc == NULL || !g_document_started) {
        return -1;
    }

    if (g_page_started) {
        if (EndPage(g_printer_dc) <= 0) {
            success = FALSE;
        }
        g_page_started = FALSE;
    }

    if (success && EndDoc(g_printer_dc) <= 0) {
        success = FALSE;
    }
    g_document_started = FALSE;

    if (g_previous_font != NULL) {
        SelectObject(g_printer_dc, g_previous_font);
        g_previous_font = NULL;
    }
    if (g_font != NULL) {
        DeleteObject(g_font);
        g_font = NULL;
    }
    DeleteDC(g_printer_dc);
    reset_state();
    if (pdf_job) {
        clear_pdf_output();
    }

    return success ? last_row : -1;
}
