#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef LONG (__cdecl *NO_ARG_PRINT_FUNCTION)(void);
typedef LONG (__cdecl *PRINT_XY_FUNCTION)(LONG, LONG, const char *);
typedef LONG (__cdecl *STRING_PRINT_FUNCTION)(const char *);
typedef LONG (__cdecl *ONE_INTEGER_PRINT_FUNCTION)(LONG);
typedef LONG (__cdecl *TWO_INTEGER_PRINT_FUNCTION)(LONG, LONG);
typedef LONG (__cdecl *THREE_INTEGER_PRINT_FUNCTION)(LONG, LONG, LONG);
typedef LONG (__cdecl *SET_FONT_FUNCTION)(const char *, LONG, LONG, LONG);

#ifdef _WIN64
#define PRINT_DLL_NAME L"print64.dll"
#else
#define PRINT_DLL_NAME L"print32.dll"
#endif

int main(void)
{
    HMODULE library;
    NO_ARG_PRINT_FUNCTION start_print;
    NO_ARG_PRINT_FUNCTION normal_font;
    NO_ARG_PRINT_FUNCTION small_font;
    NO_ARG_PRINT_FUNCTION normal_bold;
    NO_ARG_PRINT_FUNCTION small_bold;
    NO_ARG_PRINT_FUNCTION bold_font;
    NO_ARG_PRINT_FUNCTION new_page;
    NO_ARG_PRINT_FUNCTION next_page;
    NO_ARG_PRINT_FUNCTION cancel_print;
    NO_ARG_PRINT_FUNCTION get_print_status;
    NO_ARG_PRINT_FUNCTION get_rows_per_page;
    NO_ARG_PRINT_FUNCTION get_columns_per_page;
    NO_ARG_PRINT_FUNCTION clear_pdf_output;
    NO_ARG_PRINT_FUNCTION get_pdf_mode;
    NO_ARG_PRINT_FUNCTION is_pdf_printer_available;
    NO_ARG_PRINT_FUNCTION start_pdf_print;
    PRINT_XY_FUNCTION print_xy;
    STRING_PRINT_FUNCTION set_document_name;
    STRING_PRINT_FUNCTION set_pdf_output;
    ONE_INTEGER_PRINT_FUNCTION set_dialog_mode;
    TWO_INTEGER_PRINT_FUNCTION set_margins;
    TWO_INTEGER_PRINT_FUNCTION set_copies;
    TWO_INTEGER_PRINT_FUNCTION set_output;
    TWO_INTEGER_PRINT_FUNCTION set_auto_page_break;
    THREE_INTEGER_PRINT_FUNCTION print_line;
    THREE_INTEGER_PRINT_FUNCTION set_page_setup;
    SET_FONT_FUNCTION set_font;
    NO_ARG_PRINT_FUNCTION end_print;
    FARPROC procedure_address;
    LONG row;

    library = LoadLibraryW(PRINT_DLL_NAME);
    if (library == NULL) {
        printf("LoadLibrary failed: %lu\n", GetLastError());
        return 1;
    }

    procedure_address = GetProcAddress(library, "StartPrint");
    memcpy(&start_print, &procedure_address, sizeof(start_print));
    procedure_address = GetProcAddress(library, "NormalFont");
    memcpy(&normal_font, &procedure_address, sizeof(normal_font));
    procedure_address = GetProcAddress(library, "SmallFont");
    memcpy(&small_font, &procedure_address, sizeof(small_font));
    procedure_address = GetProcAddress(library, "NormalBold");
    memcpy(&normal_bold, &procedure_address, sizeof(normal_bold));
    procedure_address = GetProcAddress(library, "SmallBold");
    memcpy(&small_bold, &procedure_address, sizeof(small_bold));
    procedure_address = GetProcAddress(library, "BoldFont");
    memcpy(&bold_font, &procedure_address, sizeof(bold_font));
    procedure_address = GetProcAddress(library, "NewPage");
    memcpy(&new_page, &procedure_address, sizeof(new_page));
    procedure_address = GetProcAddress(library, "NextPage");
    memcpy(&next_page, &procedure_address, sizeof(next_page));
    procedure_address = GetProcAddress(library, "CancelPrint");
    memcpy(&cancel_print, &procedure_address, sizeof(cancel_print));
    procedure_address = GetProcAddress(library, "GetPrintStatus");
    memcpy(&get_print_status, &procedure_address, sizeof(get_print_status));
    procedure_address = GetProcAddress(library, "GetRowsPerPage");
    memcpy(&get_rows_per_page, &procedure_address, sizeof(get_rows_per_page));
    procedure_address = GetProcAddress(library, "GetColumnsPerPage");
    memcpy(&get_columns_per_page, &procedure_address, sizeof(get_columns_per_page));
    procedure_address = GetProcAddress(library, "SetAutoPageBreak");
    memcpy(&set_auto_page_break, &procedure_address, sizeof(set_auto_page_break));
    procedure_address = GetProcAddress(library, "ClearPdfOutput");
    memcpy(&clear_pdf_output, &procedure_address, sizeof(clear_pdf_output));
    procedure_address = GetProcAddress(library, "GetPdfMode");
    memcpy(&get_pdf_mode, &procedure_address, sizeof(get_pdf_mode));
    procedure_address = GetProcAddress(library, "IsPdfPrinterAvailable");
    memcpy(&is_pdf_printer_available, &procedure_address, sizeof(is_pdf_printer_available));
    procedure_address = GetProcAddress(library, "StartPdfPrint");
    memcpy(&start_pdf_print, &procedure_address, sizeof(start_pdf_print));
    procedure_address = GetProcAddress(library, "PrintXY");
    memcpy(&print_xy, &procedure_address, sizeof(print_xy));
    procedure_address = GetProcAddress(library, "SetPrintDocumentName");
    memcpy(&set_document_name, &procedure_address, sizeof(set_document_name));
    procedure_address = GetProcAddress(library, "SetPdfOutput");
    memcpy(&set_pdf_output, &procedure_address, sizeof(set_pdf_output));
    procedure_address = GetProcAddress(library, "SetPrintDialogMode");
    memcpy(&set_dialog_mode, &procedure_address, sizeof(set_dialog_mode));
    procedure_address = GetProcAddress(library, "SetPrintMargins");
    memcpy(&set_margins, &procedure_address, sizeof(set_margins));
    procedure_address = GetProcAddress(library, "SetPrintCopies");
    memcpy(&set_copies, &procedure_address, sizeof(set_copies));
    procedure_address = GetProcAddress(library, "SetPrintOutput");
    memcpy(&set_output, &procedure_address, sizeof(set_output));
    procedure_address = GetProcAddress(library, "PrintLine");
    memcpy(&print_line, &procedure_address, sizeof(print_line));
    procedure_address = GetProcAddress(library, "SetPrintPageSetup");
    memcpy(&set_page_setup, &procedure_address, sizeof(set_page_setup));
    procedure_address = GetProcAddress(library, "SetPrintFont");
    memcpy(&set_font, &procedure_address, sizeof(set_font));
    procedure_address = GetProcAddress(library, "EndPrint");
    memcpy(&end_print, &procedure_address, sizeof(end_print));

    if (start_print == NULL || normal_font == NULL || small_font == NULL ||
        normal_bold == NULL || small_bold == NULL || bold_font == NULL ||
        new_page == NULL || next_page == NULL || cancel_print == NULL ||
        get_print_status == NULL ||
        get_rows_per_page == NULL || get_columns_per_page == NULL ||
        clear_pdf_output == NULL || get_pdf_mode == NULL ||
        is_pdf_printer_available == NULL || start_pdf_print == NULL ||
        print_xy == NULL || set_document_name == NULL ||
        set_pdf_output == NULL ||
        set_dialog_mode == NULL || set_margins == NULL ||
        set_copies == NULL || set_output == NULL || print_line == NULL ||
        set_auto_page_break == NULL ||
        set_page_setup == NULL || set_font == NULL || end_print == NULL) {
        printf("One or more required exports are missing.\n");
        FreeLibrary(library);
        return 2;
    }

    printf(
        "Microsoft Print to PDF available: %ld\n",
        is_pdf_printer_available());
    if (set_pdf_output("OpenROAD12-test-output.pdf") < 0 ||
        get_pdf_mode() != 1 || clear_pdf_output() < 0 ||
        get_pdf_mode() != 0) {
        printf("PDF configuration functions failed.\n");
        FreeLibrary(library);
        return 3;
    }

    if (set_document_name("OpenROAD 12 Advanced Print Test") < 0 ||
        set_dialog_mode(1) < 0 || set_copies(1, 0) < 0 ||
        set_page_setup(0, 0, 0) < 0 || set_output(0, 0) < 0 ||
        set_margins(50, 50) < 0 || set_auto_page_break(1, 20) < 0) {
        printf("Advanced print configuration failed.\n");
        FreeLibrary(library);
        return 4;
    }

    row = start_print();
    if (row < 0) {
        printf("StartPrint was cancelled or failed.\n");
        FreeLibrary(library);
        return 5;
    }

    printf(
        "Status=%ld, rows=%ld, columns=%ld\n",
        get_print_status(),
        get_rows_per_page(),
        get_columns_per_page());

    row = normal_bold();
    row = print_xy(row, 22, "OPENROAD ADVANCED PRINT TEST");
    row = normal_font();
    row = print_xy(row + 2, 1, "Legacy: StartPrint / NormalFont / PrintXY / EndPrint");
    row = print_line(row + 1, 1, 70);
    row = set_font("Courier New", 9, 0, 1);
    row = print_xy(row + 1, 1, "Advanced: font, margins, bold, line, and new page.");
    row = next_page();
    row = small_bold();
    row = print_xy(row, 1, "SmallBold: compact bold heading.");
    row = small_font();
    row = print_xy(row + 1, 1, "SmallFont: compact 7-point text for 120-column reports.");

    if (end_print() < 0) {
        printf("EndPrint failed.\n");
        FreeLibrary(library);
        return 6;
    }

    FreeLibrary(library);
    printf("Test print submitted successfully.\n");
    return 0;
}
