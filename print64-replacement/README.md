# OpenROAD 32-bit and 64-bit printing replacement

This is a clean-room replacement for the damaged legacy `print_bak.dll`.
It includes separate builds for 32-bit OpenROAD and OpenROAD 12 64-bit and
implements the interface observed in the HLMS frame script:

| Export | OpenROAD arguments | Return |
|---|---|---|
| `StartPrint` | none | `INTEGER` row, or `-1` on cancellation/error |
| `NormalFont` | none | current `INTEGER` row, or `-1` on error |
| `SmallFont` | none | selects compact 7-point Courier New; current row, or `-1` |
| `NormalBold` | none | selects bold 10-point Courier New; current row, or `-1` |
| `SmallBold` | none | selects bold 7-point Courier New; current row, or `-1` |
| `PrintXY` | `INTEGER row`, `INTEGER column`, `VARCHAR text` | supplied row, or `-1` on error |
| `EndPrint` | none | final row, or `-1` on error |
| `SetPrintDocumentName` | `VARCHAR name` | `0`, or `-1` on error |
| `SetPrintFont` | `VARCHAR name`, `INTEGER points`, `INTEGER bold`, `INTEGER italic` | current row, or `-1` |
| `BoldFont` | none | current row, or `-1` |
| `SetPrintMargins` | `INTEGER left`, `INTEGER top` | current row, or `-1` |
| `NewPage` | none | row reset to `0`, or `-1` |
| `NextPage` | none | physically starts the next page and resets row to `0`, or `-1` |
| `PrintLine` | `INTEGER row`, `INTEGER column`, `INTEGER length` | supplied row, or `-1` |
| `CancelPrint` | none | `0`, or `-1` |
| `SetPrintDialogMode` | `INTEGER show` | `0`, or `-1` |
| `SetPrintCopies` | `INTEGER copies`, `INTEGER collate` | `0`, or `-1` |
| `SetPrintPageSetup` | `INTEGER orientation`, `INTEGER paper`, `INTEGER duplex` | `0`, or `-1` |
| `SetPrintOutput` | `INTEGER color`, `INTEGER quality` | `0`, or `-1` |
| `GetPrintStatus` | none | `0` idle or `1` active |
| `GetRowsPerPage` | none | row capacity, or `-1` |
| `GetColumnsPerPage` | none | column capacity, or `-1` |
| `SetAutoPageBreak` | `INTEGER enabled`, `INTEGER minimum_previous_row` | `0`, or `-1` |
| `StartPdfPrint` | none | opens Save As; starting row, or `-1` |
| `SetPdfOutput` | `VARCHAR path` | enables direct PDF; `0`, or `-1` |
| `ClearPdfOutput` | none | disables direct PDF; `0`, or `-1` |
| `GetPdfMode` | none | `0` printer mode or `1` PDF mode |
| `IsPdfPrinterAvailable` | none | `1` available, `0` unavailable, or `-1` while printing |

The output uses 10-point Courier New and interprets `PrintXY` coordinates as
text rows and columns. Column 1 is the left margin. Row 0 is the first printable
row. Long output automatically starts another page. `SmallFont()` selects
7-point Courier New so legacy 120-column reports fit more reliably.

## Build

Requirements:

- Windows 10 or Windows 11 x64
- Visual Studio 2022 with **Desktop development with C++**
- Windows 10/11 SDK

Open **x64 Native Tools Command Prompt for VS 2022**, change to this directory,
and run:

```bat
build_x64.bat
```

To build both versions, run:

```bat
build_all.bat
```

The outputs are:

```text
bin\x86\print32.dll
bin\x64\print64.dll
```

Windows requires separate DLLs for 32-bit and 64-bit processes. A single DLL
cannot be loaded by both architectures. Both builds expose the same functions
and use `OpenROAD 12 Reports` as the Windows print job name.

The included `build_mingw_x64.sh` is the reproducible cross-build used to
produce the supplied x64 DLL. Most Windows users should use `build_x64.bat`
and the Visual Studio project instead.

The project uses the static C runtime (`/MT`), avoiding a dependency on a
separate Visual C++ runtime DLL.

## Test outside OpenROAD first

For 64-bit testing, from the same x64 tools prompt:

```bat
cd test
build_test_x64.bat
test_print64.exe
```

The supplied binaries also include `bin\x86\test_print32.exe` for testing
`print32.dll` from a 32-bit process.

For the first test, select **Microsoft Print to PDF** in the printer dialog.

## Save as PDF

The DLL supports Windows' built-in **Microsoft Print to PDF** queue in two
ways. `StartPdfPrint()` opens a standard Windows **Save As** window and then
starts the print job. Use it instead of `StartPrint()`:

```openroad
prow = StartPdfPrint();
if prow >= 0 then
    prow = NormalFont();
    prow = PrintXY(prow, 1, 'ACCOUNT INFORMATION');
    prow = EndPrint();
endif;
```

For unattended output, set the complete filename before calling the existing
`StartPrint()` procedure:

```openroad
prow = SetPdfOutput('C:\Reports\HLMS_Account.pdf');
prow = StartPrint();
if prow >= 0 then
    prow = NormalFont();
    prow = PrintXY(prow, 1, 'ACCOUNT INFORMATION');
    prow = EndPrint();
endif;
```

`SetPdfOutput` requires a filename ending in `.pdf`. A relative path is
accepted, but an absolute path is safer for a deployed OpenROAD application.
PDF mode bypasses the printer-selection dialog and is cleared automatically
when `EndPrint()` or `CancelPrint()` finishes the job. Call `ClearPdfOutput()`
before `StartPrint()` to return to normal printer mode. `GetPdfMode()` reports
the current mode, and `IsPdfPrinterAvailable()` checks whether the required
Windows printer queue is installed.

The normal `StartPrint()` dialog remains Windows-controlled. A user may also
select **Microsoft Print to PDF** from its printer list manually. The dedicated
`StartPdfPrint()` procedure is the predictable way to show a PDF filename
window without first asking the user to select a printer.

If `IsPdfPrinterAvailable()` returns `0`, enable **Microsoft Print to PDF** in
Windows Optional Features. The direct PDF feature depends only on that standard
Windows printer driver; it does not bundle a third-party PDF library.

## Printer-selection mode

The default behavior shows the Windows printer-selection dialog.

To print directly through the Windows default printer without showing the
dialog, set this environment variable before starting OpenROAD:

```bat
set OPENROAD_PRINT_MODE=default
```

Do not set the variable, or set it to `dialog`, to show the dialog. The older
`PRINT64_MODE=default` setting remains supported for compatibility.

## OpenROAD setup

1. Keep the original legacy DLL as a backup. Do not overwrite it during the
   first test.
2. Copy the DLL matching the OpenROAD process to a stable application folder.
   For 64-bit OpenROAD 12, for example:

   ```text
   C:\HLMS\lib\print64.dll
   ```

3. Add the complete DLL path to `II_LIBU3GL` before starting Workbench or the
   runtime:

   ```bat
   set II_LIBU3GL=C:\HLMS\lib\print64.dll;%II_LIBU3GL%
   ```

4. Start OpenROAD from that same command prompt and test a small report.

If the OpenROAD 3GL component has an explicit library filename, set its Library
property to `C:\HLMS\lib\print64.dll`. If it is hardcoded to
`print_bak.dll`, copy the new x64 DLL under that filename only after backing up
the old file.

For a 32-bit OpenROAD installation, use `bin\x86\print32.dll` instead. Never
place both architectures under the same active filename in the same folder.

Existing calls should remain unchanged:

```openroad
prow = startprint();
prow = NormalFont();
prow = printxy(prow, 20, 'TEST PRINT');
prow = printxy(prow + 1, 1, 'ACCOUNT INFORMATION');
prow = endprint();
```

For a legacy 120-column report, use the existing call unchanged:

```openroad
prow = SmallFont();
prow = PrintXY(1, 1, '120-column report heading');
```

Legacy billing-statement emphasis calls are also supported unchanged:

```openroad
drow = NormalBold();
prow = PrintXY(prow, 3, 'GOOD NEWS!');
drow = NormalFont();

drow = SmallBold();
prow = PrintXY(prow + 1, 1, 'Compact bold heading');
drow = SmallFont();
```

## Advanced OpenROAD example

All advanced parameters use OpenROAD 3GL-safe `INTEGER` and `VARCHAR` values.
Call `SetPrintDocumentName`, `SetPrintDialogMode`, `SetPrintCopies`,
`SetPrintPageSetup`, and `SetPrintOutput` before `StartPrint`. Font and margin
procedures may be called before or during an active job.

```openroad
prow = SetPrintDocumentName('HLMS Account Summary');
prow = SetPrintMargins(50, 50); /* hundredths of an inch */
prow = SetPrintDialogMode(1);   /* display the Windows dialog */
prow = SetPrintCopies(2, 1);    /* two copies, collated */

/* Landscape, A4, long-edge duplex */
prow = SetPrintPageSetup(2, 9, 2);

/* Color, high quality */
prow = SetPrintOutput(2, -4);

prow = StartPrint();

rows_available = GetRowsPerPage();
columns_available = GetColumnsPerPage();

prow = BoldFont();
prow = PrintXY(prow, 20, 'ACCOUNT SUMMARY');

prow = NormalFont();
prow = PrintXY(prow + 2, 1, 'Account Number: ' + applicno);
prow = PrintLine(prow + 1, 1, 75);

/* Font name, point size, bold flag, italic flag */
prow = SetPrintFont('Courier New', 9, 0, 1);
prow = PrintXY(prow + 1, 1, 'Italic detail text');

prow = NewPage();
prow = NormalFont();
prow = PrintXY(prow, 1, 'Page two');

prow = EndPrint();
```

Use fixed-width fonts such as `Courier New` or `Consolas` when column alignment
matters. `SetPrintMargins(50, 50)` means half an inch from the left and top.
Valid font sizes are 4 through 72 points; valid margins are 0 through 500
hundredths of an inch. `CancelPrint()` aborts the active job without completing
it.

## Printer dialog and device options

Call these procedures before `StartPrint()`:

```openroad
/* 1 shows the dialog; 0 prints directly to the Windows default printer */
prow = SetPrintDialogMode(1);

/* copies: 1-999; collate: 0 off, 1 on */
prow = SetPrintCopies(1, 0);

/* orientation, paper code, duplex */
prow = SetPrintPageSetup(1, 1, 1);

/* color mode and quality */
prow = SetPrintOutput(0, 0);
```

Common page setup values:

| Setting | Values |
|---|---|
| Orientation | `0` printer default, `1` portrait, `2` landscape |
| Paper | `0` printer default, `1` Letter, `5` Legal, `9` A4 |
| Duplex | `0` printer default, `1` simplex, `2` long-edge, `3` short-edge |
| Color | `0` printer default, `1` monochrome, `2` color |
| Quality | `0` default, `-1` draft, `-2` low, `-3` medium, `-4` high, or DPI from 72-2400 |

The selected printer driver may ignore an unsupported paper size, duplex mode,
color mode, or quality. With `SetPrintDialogMode(1)`, the user can review or
override the configured defaults using the Windows printer dialog and its
**Properties** button. With `SetPrintDialogMode(0)`, the job uses the Windows
default printer without displaying the dialog.

`GetRowsPerPage()` and `GetColumnsPerPage()` are available after `StartPrint()`
and let the OpenROAD report adapt to the selected printer, paper, orientation,
font, and margins. The dialog's page-range controls remain disabled because a
`PrintXY` report is generated incrementally and its final page count is not
known when the dialog opens.

## Legacy automatic and explicit page breaks

Automatic legacy page detection is enabled by default. `PrintXY()` starts a
clean physical page when the requested row resets to `0` or `1` after the
previous printed row reached at least `20`. This preserves existing OpenROAD
reports that use this pattern without a separate page procedure:

```openroad
pgno = pgno + 1;
prow = 1;
prow = PrintXY(prow, 30, 'Pag-IBIG Fund');
```

The row reset is detected inside `PrintXY()`, which ends the current page,
starts the next page, preserves the active font, and prints the new heading at
the requested row. Same-row calls used to print several columns or emphasize
text do not trigger a page break.

The behavior can be configured before `StartPrint()`:

```openroad
/* enabled, minimum previous row */
prow = SetAutoPageBreak(1, 20);
```

Use `SetAutoPageBreak(0, 20)` to disable implicit detection. Values from `2` to
`1000` are accepted for the minimum previous row.

New or revised reports may use the explicit procedure instead:

```openroad
pgno = pgno + 1;
prow = NextPage();
if prow >= 0 then
    prow = PrintXY(prow + 1, 30, 'Pag-IBIG Fund');
endif;
```

`NextPage()` and `NewPage()` perform the same operation. Both end the current
physical page, start a clean page, preserve the selected font, and return row
`0`. Calling either procedure does not cause a second automatic break because
the internal current row has already been reset.

## Important validation

Before loading the DLL in OpenROAD, verify the build:

```bat
dumpbin /headers bin\x86\print32.dll | findstr /i "machine x86"
dumpbin /exports bin\x86\print32.dll
dumpbin /headers bin\x64\print64.dll | findstr /i "machine x64"
dumpbin /exports bin\x64\print64.dll
```

The export list must contain the exact undecorated names:

```text
StartPrint
NormalFont
SmallFont
NormalBold
SmallBold
PrintXY
EndPrint
SetPrintDocumentName
SetPrintFont
BoldFont
SetPrintMargins
NewPage
NextPage
PrintLine
CancelPrint
SetPrintDialogMode
SetPrintCopies
SetPrintPageSetup
SetPrintOutput
GetPrintStatus
GetRowsPerPage
GetColumnsPerPage
SetAutoPageBreak
StartPdfPrint
SetPdfOutput
ClearPdfOutput
GetPdfMode
IsPdfPrinterAvailable
```

Test this replacement in a non-production OpenROAD environment first. The
legacy binary had no usable export/import metadata, so its exact internal font,
margin, and printer-dialog choices could not be recovered. Those presentation
details may require adjustment after comparing one sample printout.
