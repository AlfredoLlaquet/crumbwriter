In this file, the agents must maintain the change history, record the decisions made, keep an up-to-date map of all repository files explaining their purpose, explain the directives to be followed, and document how new decisions translate into new or updated directives and files. This documentation file can grow as much as convenience requires. At the same time, information about old decisions, functionalities, or actions that are no longer applicable and whose interest has become only historic may be erased.

# Crumb Writer

Version 4.1.3. Created and directed by Alfredo Llaquet-Alsina. Implemented by ChatGPT.

## Project continuation

Crumb Writer development has ended. Its successor is [Pretty Writer™](https://github.com/AlfredoLlaquet/prettywriterapp). Crumb Writer 4.1.3 and its published assets remain available. On December 14, 2026, the notice at the top of [README.md](README.md) began pointing directly to the Pretty Writer™ repository. The public link stays the same as new versions appear. This change affects only the documentation. The author biography appears immediately before the Nerd Section.

## Contents

- [Decisions and maintenance directives](#decisions-and-maintenance-directives) · [Change history](#change-history) · [Complete repository file map](#repository-file-map)
- [Version 4 development guide](#version-4-development-guide) · [Pretty Text tables](#pretty-text-tables) · [Version 3.3 implementation guide](#version-33-implementation-guide) · [Software project working rules](#software-project-working-rules) · [Source and maintenance notes](#source-map-and-maintenance-notes)
- [Build, update and launch](#build-update-and-launch) · [Mode and manuscript structure](#mode-and-manuscript-structure) · [Word counts](#word-counts-statistics-and-daily-totals)
- [Appearance and editing](#appearance-and-editing) · [Navigation and window keys](#navigation-and-window-keys) · [Symbols](#insert-symbol) · [Window layouts](#window-and-panel-layouts) · [Live movement selections](#live-movement-selections)
- [Search and replacement](#search-and-replacement) · [Characters and Recurring](#characters-and-recurring) · [Word tools and links](#word-tools-web-addresses-and-status) · [American English spelling](#american-english-spelling)
- [Named bookmarks](#named-bookmarks) · [Saving, closing and recovery](#saving-closing-and-recovery) · [Implementation and maintenance](#implementation-and-maintenance)
- [Building and publishing installers](#building-and-publishing-the-installers) · [Verification](#verification) · [Visual checks](#visual-checks-for-controls-and-windows) · [Focused checks for 2.6 controls](#focused-maintenance-checks-for-the-26-controls)

## Software Project Working Rules

Design the code for ChatGPT agents who will maintain it. Prioritize application performance, reliability, and robustness. Apply the following priorities in order.

1. Treat the current code and documentation as a description of the implementation. Replace any part when a better approach serves the project and the priorities below. Update conflicting maintenance rules accordingly.
2. Trace each change through the entire application, including configuration, input, layout, selection, undo, native storage, reopening, export, auxiliary operations, help and tests. A cell, word or paragraph must represent the same content wherever it is used.
3. Collect decisions at the beginning of a process or in its configuration. Display noncritical errors and warnings as work proceeds and collect them for a final report.
4. Recover from unexpected failures, bypass a failing item when possible, and complete the remaining work. Preserve partial results when doing so is safe for critical existing data. The output being generated is replaceable. Protect existing manuscripts and their companions.
5. Use everyday language and make the result of each action visible at the point of use. Show progress during every automatic process, including short ones. Let writers pause, resume, and cancel processes. Collect and reuse data where it speeds subsequent work.
6. Compare related features and their specifications. Design their controls and behavior together to give the writer a consistent, flexible experience that incorporates the best of those features.

These priorities take precedence over architecture and style. Give each component a recognizable purpose, keep its dependencies discoverable, and minimize the context a ChatGPT agent needs to change it safely. Avoid unnecessary complexity, abstraction, fragmentation, and duplication. Use a single agent unless Alfredo directs otherwise.

Maintain extensive, detailed, organized, navigable documentation for human readers. Exercise both changed and existing behavior exhaustively. Use each feature through the same entry points a writer uses. Review the result against the request, repair substantive defects or omissions, and update the change history, decisions, directives, and affected file descriptions together.

## Decisions and maintenance directives

Read this document before changing the repository. In the same change, enter the date, the decision, its reason, and the affected files in the history or decision record. Revise the corresponding directive or technical section. Add, rename or remove paths in the file map as the tree changes. Record what was verified so the next maintainer can reproduce the check. Retain superseded decisions in the history and keep the operational guidance current.

| Decision and reason | Directive for subsequent work | Files that carry the decision |
| --- | --- | --- |
| One maintenance document. The November 30 migration brought the former manual and the project record together. | Keep the opening paragraph verbatim and first. The entire root AGENTS.md is the one-sentence pointer to this guide. Keep the README’s exact bold-name attribution immediately after its title and the prescribed About the Author section immediately before the Nerd Section. Present purpose, scope, installation and use first, with technical details collected in the final Nerd Section. Maintain these rules, the history, technical reference and complete file map together. For a manual rename, update its README link, both installation paths and every platform check that expects the installed filename. | [AGENTS.md](AGENTS.md), [BETTER_AGENTS.md](BETTER_AGENTS.md), [README.md](README.md), [Makefile](Makefile), [CMakeLists.txt](CMakeLists.txt), [platform packaging](#platform-packaging), [workflows](#github-workflows) |
| One physical line carries one crumb or prose paragraph. A paragraph can wrap around Saturn and still count as one file line. | Derive the mode from the first line. Preserve the distinction between disk bytes, parser character offsets and Qt cursor offsets when changing count, selection, search or formatting behavior. Check the first-line work title separately when counting a single crumb. | [C parser](src/crumb.c), [model](src/qt/crumbmodel.cpp), [Qt text adapter](src/qt/manuscripttext.cpp), [model tests](tests/qt/test-model.cpp) |
| A writer can keep several documents open while a save is in flight. | Keep each document’s state with its session, save its latest revision on an accepted close, protect against external file changes, and carry the companion data to the correct destination on Save As or recovery. | [Session](src/qt/manuscriptsession.cpp), [document store](src/qt/documentstore.cpp), [disk operations](src/storage.c), [companion writer](src/qt/textcompanion.cpp), [save tests](tests/qt/test-documentstore.cpp) |
| Version 4 places each Generic heading marker on the same line as the title. Earlier editions used separate underline rows. | Use the Pretty Text parser in the editor, outline, and rich export. Restrict earlier rules to import and conversion. Accept both keyboard and input-method events for Style and lookup sequences. | [Pretty Text](src/qt/prettytext.h), [legacy conversion](src/qt/formatcompanion.cpp), [editor](src/qt/manuscripteditor.cpp), [formatted export](src/qt/formatprose.cpp), [editor tests](tests/qt/test-editor.cpp) |
| Writers read the same README on GitHub and in offline Help. The F1 keyboard reference also describes the controls. | When a command, dependency or build instruction changes, update the relevant reader instructions, shortcut reference and maintenance section. Exercise changed controls through their normal entry points and use the native appearance checks for visual changes. | [README](README.md), [Help](src/qt/helpwindow.cpp), [shortcuts](src/qt/preferences.cpp), [Qt resources](data/crumbwriter.qrc), [visual checks](#visual-checks-for-controls-and-windows) |
| Published installers are versioned with matching source and notices. | Take the version from the application header. Check installer names against the README and release notes. Stage the final tracked files before regenerating the OpenBSD distfile checksum. Verify a release on its intended source revision. | [Version](src/qt/buildinfo.h), [asset names](packaging/release/assets.py), [release checks](tests/test-release-assets.py), [port distfile builder](packaging/openbsd/dist.py), [release workflow](.github/workflows/release.yml) |

## Change history

On December 9, 2026, the notice at the top of README.md on both main and development was updated to point to AlfredoLlaquet/prettywriterapp.

GitHub published [Crumb Writer 4.1.3](https://github.com/AlfredoLlaquet/crumbwriter/releases/tag/v4.1.3) as an immutable release from [f7e2c49f](https://github.com/AlfredoLlaquet/crumbwriter/commit/f7e2c49fd9ce99e8cd0d932a78b80bf2cfde4846). The [release workflow](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47214884229) built and tested six installers, compared the uploaded assets with the local SHA-256 checksums, and verified GitHub’s signed release record. Linux ships one x86_64 Flatpak and a matching source archive. The [FreeBSD 15.1 upgrade run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47214869758) also exercised the previous development package. The public revision is 4.1.3_3. The [download table](README.md#download-crumb-writer) links directly to the verified assets.

| Published download | SHA-256 |
| --- | --- |
| [crumbwriter-4.1.3_3-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.1.3/crumbwriter-4.1.3_3-FreeBSD-15-amd64.pkg) | `fa97c18e6a81f57fc7e8802029f50aaee63fefce1372c294cc6386da72f941cb` |
| [CrumbWriter-4.1.3-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.1.3/CrumbWriter-4.1.3-Linux-x86_64.flatpak) | `b7e62736030f1657b2ae362a57de13afdae0c60faeb53ca576e893d2a95f841e` |

The 4.1.3 release candidate lists a single Linux x86_64 Flatpak and its matching sources. FreeBSD 15 uses revision 3 to upgrade the previously distributed revision 2. The release checkout contains the installation and verification instructions shown in offline Help. Direct asset links are added to the public guide after publication. The release also updates the OpenBSD port version and distfile checksum. [Install guide](README.md#download-crumb-writer) · [Release filenames](packaging/release/assets.py) · [Download tests](tests/test-release-assets.py) · [OpenBSD port](packaging/openbsd/port/Makefile)

The first cross-platform release run exposed a crash on both Mac architectures when the About window closed. Its layout handler now leaves deferred deletion entirely to Qt. The theme and window tests open, size, close and destroy the dialog. The Flatpak build trusts the exact checkout directory mounted in its SDK container, and release checks may read the previous FreeBSD package for upgrade testing. A test commit marked `[flatpak]` runs the bundle build and its installation test. A commit marked `[release]` is exercised by the full release workflow on the matching release branch. [About window](src/qt/aboutdialog.cpp) · [Appearance tests](tests/qt/test-appearance.cpp) · [Build checks](.github/workflows/check.yml) · [Release workflow](.github/workflows/release.yml)

Native release checks exercise Generic Enter and the separately inserted title-side blank lines on Wayland, measure the complete painted caret at the screen’s device-pixel ratio with blinking disabled, compare input-method rectangles in widget coordinates on Windows, and wait for the Saved notice before opening the table manuscript to verify the exact bytes. This lets Windows replace the destination without a concurrent test reader holding the file open. The FreeBSD 15.1 builder uses the signed 15.1 package snapshot for its Qt libraries and for a complete X11 KWin, Breeze and Plasma TaskManager installation. The separate clean installation VM uses its normal repositories to check the resulting package with current dependencies. [Wayland](tests/check-wayland.py) · [Input method](src/qt/manuscripteditor.cpp) · [Table saves](tests/qt/test-tablecommands.cpp)

On December 3, 2026, FreeBSD 15.1 development revision 4.1.3_2 separated the writing view’s table layout from the native character grid. Each cell shapes its own styled paragraphs at the writing font’s natural size. The row supplies the active highlight and one Visit history destination. Ordinary empty paragraphs keep their configured height while visited. Enter opens a full-height typing line, and composition temporarily expands an existing blank. See the [row layout](src/qt/tableview.cpp), [writing view](src/qt/editortableview.cpp), [history](src/qt/navigation.cpp), [blank-line checks](tests/qt/test-titlespacing.cpp), [table interaction checks](tests/qt/test-tableediting.cpp), and [history checks](tests/qt/test-navigation.cpp).

Blank lines and titles containing only their hidden prefix draw the caret to the measured line height even with a DejaVu-only font configuration. The revision 2 interaction checks revisit a regular blank, compose and cancel text there, leave an Enter-created line and return, and compare the actual caret heights. Table checks measure a glyph at three window widths, move through a row taller than the viewport, sample the highlight in its empty neighbor, use genuine mouse events to select a word spanning source lines, exercise text replacement by an input method, and restore a row visit after resizing. Run `tests/qt/test-titlespacing`, `tests/qt/test-tableediting`, and `tests/qt/test-navigation` alongside the full suite. The X11 appearance check captures the same table in both representations and both themes.

The [verified 4.1.3_2 FreeBSD package](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47175911066/artifacts/15762515347) was built from [d0c4748a](https://github.com/AlfredoLlaquet/crumbwriter/commit/d0c4748af0681732992ecdc3a9098fce572d3833). The [FreeBSD 15.1 run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47175911066) exercised the editor suite, both desktop themes and real keyboard input. A clean FreeBSD 15.1 system installed the package, tested the upgrade from 4.1.3_1 to 4.1.3_2, opened the installed application, and removed it. The amd64 package SHA-256 is `c785a40cb76299977ef8bbdc3444a8ebb766a7c0058559a79fd6f9637b32b260`.

The FreeBSD 15.1 revision 4.1.3_1 uses the same logical cell and emphasis rules for typing, deletion, search, spelling, and export. Distinct padding preserves significant spaces and explicit line breaks without changing grid width. Generic mode gives the current writing line its regular height, independently of the real separator left behind it. The caret, proposed list prefix, and title-spacing hint draw with the line’s actual font. The Writing tab groups the live-save interval directly below its switch. Regression checks use exact reopened and exported text, painted glyphs, actual cursor geometry, and desktop keyboard input. [Editor](src/qt/manuscripteditor.cpp) · [Cell edits](src/qt/editortable.cpp) · [Search and spelling offsets](src/qt/searchtext.cpp) · [Physical keyboard checks](tests/check-krohnkite.py)

The [4.1.3_1 package](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47158813039/artifacts/15753881143) was built from [a2fb091a](https://github.com/AlfredoLlaquet/crumbwriter/commit/a2fb091a8ccef25720dc39737615006b1617106f). The [native FreeBSD 15.1 run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47158813039) exercised physical keyboard entry under KWin and Krohnkite. A second FreeBSD 15.1 installation verified installation, upgrading, opening the installed editor, and removal while preserving the sample manuscript, companions, and settings. The amd64 package SHA-256 is `7a846ac4818d89f23d9d96ef75d599929fd3bb1595dbfa5aa2f2f741d813e200`.

The CMake build on ELF now compiles the editor and its consumers with the same position-independent C++ code as the make build. Previously, a binary built against Qt 6.8 could copy Qt objects into the executable and crash during startup with a newer Qt library. The same CMake binaries pass all 32 suites with Qt 6.8.2 and Qt 6.11.3. A separate deterministic check rendered and reopened 20,000 grids with variable widths, Unicode, spaces, and hard breaks and compared every cell and the regenerated grid. [CMake configuration](CMakeLists.txt) · [Grid regression tests](tests/qt/test-prettytable.cpp)

On December 3, 2026, development advanced to 4.1.3. Spacing became a preference of the writer. Two people can open the same manuscript with different blank-line heights. Generic mode stores real blank lines and Crumb mode draws its paragraph gap after the last wrapped row. Title-side insertion, shared-line precedence and the red writing hint still follow the adjacent title. Old `.fmt` files play no part in opening, identifying, saving, copying or recovering a manuscript. The two mode tabs replace the file-specific controls. [Preferences](src/qt/preferences.cpp) · [Editor layout](src/qt/manuscripteditor.cpp) · [Native saves](src/qt/documentstore.cpp)

Generic manuscripts gained editable text tables. The Table menu creates the padded Unicode grid immediately. The writing view edits cells through a mapping to those same source characters. Text editing, navigation, resizing, repair and interchange all share the grid model. [Table operations](src/qt/prettytable.cpp) · [Editor commands](src/qt/editortable.cpp) · [Table menu](src/qt/tablecommands.cpp) · [Formatted export](src/qt/formattables.cpp)

The About window now sets its minimum from its text and controls. Adding a Character or Recurring term selects it at the top of the visible list while preserving typing focus. Selecting a title puts its first wrapped line at the beginning of the writing area. The symbol picker now includes Unicode 18.0 emoji, colored dots, signs, punctuation and Latin characters. The next public Linux release uses one x86_64 Flatpak based on KDE 6.11. The OpenBSD port continues to identify its published source archive. [Navigation](src/qt/navigation.cpp) · [Term lists](src/qt/synonympanel.cpp) · [About](src/qt/aboutdialog.cpp) · [Catalog generator](data/update-symbols.py) · [Flatpak](packaging/flatpak/org.thecrumbs.CrumbWriter.json)

The 4.1.3 spacing, settings, editing, smart list, title and interchange checks passed on Qt 6.8.2 with both the offscreen and X11 platforms. Tests cover two simultaneously open manuscripts, ordinary and title Enter, list numbering across several blanks, native caret geometry during composition and font sizes in HTML, DOCX and ODT. The About, symbol and navigation work also passed dedicated X11 interface checks. [Settings tests](tests/qt/test-manuscriptoptions.cpp) · [Smart lists](tests/qt/test-smartlists.cpp) · [Office formats](tests/qt/test-interchange.cpp) · [Desktop audit](tests/qt/gui-audit-windows.cpp)

Native FreeBSD 15.1 testing exposed two assumptions. A narrow table wrapped its right border because DejaVu Serif’s hinted glyphs occupied more pixels than their requested stretch predicted. The editor now measures the stretched font and corrects any remaining excess advance. The KDE shortcut test now checks the real blank inserted by Generic Enter before testing that the wordless dictionary and title-style commands consume their second key. Both corrections were reproduced on X11 with Qt 6.11.3 and a DejaVu-only font profile. [Table layout](src/qt/tableview.cpp) · [Layout regression](tests/qt/test-tableediting.cpp) · [Krohnkite keyboard checks](tests/check-krohnkite.py)

The [verified 4.1.3 FreeBSD package](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47137286741/artifacts/15745141083) was built from [a35c798e](https://github.com/AlfredoLlaquet/crumbwriter/commit/a35c798e3a5bf30b09897a8be8ab787bd5781fb4). The [native FreeBSD 15.1 run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47137286741) compiled the editor, ran the test suite, checked the KDE light and dark views, and exercised keyboard input under Krohnkite. A separate clean FreeBSD 15.1 instance verified installation, upgrades from 4.0 and 4.1.2, and removal, including preservation of the sample manuscript, companions and preferences. The amd64 package SHA-256 is `aeb4e95b4556e27dfc24c65462b2eb6ae852a5e6443f981cf3ce25bb2d344c7c`. The targeted build produced one installation package.

On December 2, 2026, development advanced to 4.1.2. The normal writing view explains refused clipboard pastes in the manuscript notice. Name the symbol, say whether it marks bold text, italic text, a title or a divider, and direct the writer to View → Show pretty text. The four guillemets are absent from the bundled symbol data, including searches through older favorites and recent selections. [Paste handling](src/qt/editorinput.cpp) · [Catalog](data/symbols.tsv)

Ctrl+Shift+C and Ctrl+Shift+R reveal the corresponding term list, select the entry and center it vertically, including at the ends of the list. Preserve the active typing focus, manuscript selection and clipboard. A recognized alias selects its existing entry. The Characters and Recurring headings and search fields use the same bold, one-action-per-line presentation as the navigation headings. [Term lists](src/qt/synonympanel.cpp) · [Shared hints](src/qt/panelsearch.cpp) · [Writing command checks](tests/qt/test-writingcommands.cpp)

Paragraph spacing has its own Settings tab. Its two values are percentages of writing font height, initially 25 in Crumb mode and 0 in Generic mode. Scale the gap after the last wrapped row. Keep title spacing, source editing and manuscript bytes independent of the paragraph gap. Each spacing tab compares only its own General and Current manuscript values. Apply both tabs in one guarded companion write. Read older title-only files with the factory percentages so that changing General cannot alter their appearance on reopening. [Spacing values](src/qt/writingspacing.h) · [Settings](src/qt/manuscriptoptions.cpp) · [Layout](src/qt/manuscripteditor.cpp) · [Regression checks](tests/qt/test-titlespacing.cpp)

For the direct-add focus check, activate the test window and wait for the manuscript to receive keyboard focus before invoking either shortcut. An X11 server without a window manager can show a window with no active widget. In that state the added row was visible and selected, but there was no typing focus to preserve. The corrected shortcut test passed three times on X11 before repeating the FreeBSD run.

The FreeBSD 15.1 build of 4.1.2 passed the editor tests, the KDE typing check and all 1,022 contrast measurements. A clean FreeBSD 15.1 VM upgraded both 4.0_3 and 4.1.1 to 4.1.2, launched the installed editor and removed it. The test manuscript, its companion files and the editor preferences matched their original bytes after each upgrade and removal. The SHA-256 of `crumbwriter-4.1.2-FreeBSD-15-amd64.pkg` is `e5e807e461948840441dd83833d941a4ab1a55c1910b47ce5c441f0ba70b6738`. [Tested source](https://github.com/AlfredoLlaquet/crumbwriter/commit/cf7b3ca0f2a52fb1f47718496b11831e51512417) · [Native checks](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46946087383) · [Test package (ZIP)](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46946087383/artifacts/15642437643)

On December 2, 2026, development advanced to 4.1.1. The Visit history, Genres, and Titles heading and search hints show one action per line with bold shortcuts. The formatted Generic editor uses the same positional rule for red writing and for title-spacing heights. It paints “Leave this line blank for title spacing.” in light red on the active empty spacing line. Native composition displaces the hint while a word is being composed. Coloring and hint painting leave manuscript bytes, word counts, selection, undo, raw editing, and exports independent of these writing aids.

Hovering over any column in an Occurrences row opens the complete physical paragraph in a reading-width hint. Use the existing occurrence index to display all matching spans for that character, recurring term, or genre, including intersecting spans. Escape literal markup, preserve Unicode, and keep the compact cell excerpt and exact Go to destination independent of the hover text. Screen-sized bounds and a vertical scrollbar keep oversized paragraphs readable. The FreeBSD-only workflow also exercises an upgrade from the preceding available development package when its version lies below the current build and differs from the published upgrade source. [Navigation hints](src/qt/navigation.cpp) · [Spacing colors](src/qt/editorcolors.h) · [Writing view](src/qt/editorviewport.cpp) · [Occurrences](src/qt/synonymresults.cpp) · [Native checks](.github/workflows/check.yml)

The FreeBSD 15.1 appearance check also exposed an oversized Insert Symbol dialog when a fallback font reported an extreme glyph measurement. Keep the width of each catalog sample within four font heights and check that the picker fits the screen in each theme. The search for a prior development package skips rebuilds of the same version. [Picker](src/qt/symbolpicker.cpp) · [Appearance check](tests/qt/gui-audit-windows.cpp)

The FreeBSD 15.1 native build of 4.1.1 passed the editor tests, the KDE typing test, and all 1,008 contrast checks across the light, dark, and desktop themes. Insert Symbol measured 660 × 500 in each theme. A clean VM upgraded both the published 4.0_3 package and the 4.1 development package to 4.1.1, launched 4.1.1, and removed it. The test manuscript, companion files, and preferences matched their original bytes after each upgrade and removal. The SHA-256 of `crumbwriter-4.1.1-FreeBSD-15-amd64.pkg` is `52f94fe3353a6f52d16861e6fd2bb88ab240a5091f4eaec51a2867a96e998818`. [Tested source](https://github.com/AlfredoLlaquet/crumbwriter/commit/df54277ca969bdd225269b0f88597b824801d937) · [Native checks](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46928162921) · [Test package (ZIP)](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46928162921/artifacts/15634385945)

On December 2, 2026, development advanced to 4.1. A title followed by exactly one blank above a new title shares that blank. Only an empty line suppresses insertion. An adjacent regular line’s configured height still applies when it contains words. The editor uses 25-character dividers, upgrades whole 40-character dividers, and excludes dividers from Visit History. Normal input rejects reserved markup through the keyboard, input methods, clipboard, replacement and Insert Symbol. The source view accepts literal characters. The per-manuscript guillemet switch was retired. Help, toolbar, menus and the format reference use “divider” throughout.

The toolbar places Open, Save, Crumb or Paragraph, Find, and Font together. Its checkable Divider button shares the insertion restriction for lines sized by neighboring titles. Settings omits the markup sample. Bookmarks can move a selected entry to the manuscript caret without changing its name or category. The list labels describe their keyboard commands. About displays the complete BSD first badge above the text and gives the license summary sufficient height.

For a FreeBSD 15 development test, include `[freebsd15]` in the head commit message on the working branch. The [build workflow](.github/workflows/check.yml) builds one native amd64 package, runs the editor suite and native desktop checks on 15.1, and exercises upgrading the latest published package in a clean VM. Download **freebsd15-installer** from the completed run. Regular pushes, pull requests and release calls retain their full platform matrix. The [package installation test](packaging/unix/test-install.sh) recognizes either a real prior release or the synthetic fixture used by the full matrix.

The December 2 FreeBSD 15.1 build passed the native editor tests, the light and dark appearance checks, and the KDE desktop checks. In a separate clean VM, the installation test upgraded the published 4.0_3 package to 4.1, launched 4.1, and removed it. It compared the test manuscript, its companion files, and the saved preferences byte for byte after the upgrade and again after removal. The SHA-256 of the extracted `crumbwriter-4.1-FreeBSD-15-amd64.pkg` is `2e0fe0b0dead86e45a857e0a178b76bcc4fb8754378e87ea6c6e6ddffe8521b5`. [Tested source](https://github.com/AlfredoLlaquet/crumbwriter/commit/9e27771d646734b9eace9a675bae10e3d95ed82e) · [Native checks](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46906384341) · [Test package (ZIP)](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46906384341/artifacts/15620950114)

On December 2, 2026, GitHub published [Crumb Writer 4.0](https://github.com/AlfredoLlaquet/crumbwriter/releases/tag/v4.0) as an immutable release from [the tested commit](https://github.com/AlfredoLlaquet/crumbwriter/commit/1bfee9e23979371a59f385cdf40fc2306b4716a5). The [release workflow](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46852463060) verified the native installers and the release record. After publication, the README download table, commands, source instructions, and checksum links were updated to match the release assets. The OpenBSD port retains the checksum of the source archive attached to the tag.

On December 2, 2026, the 4.0 release candidate corrected forward Delete (Supr) in the literal Pretty Text view. A Delete key event carrying U+007F must run the same editor command as one with an empty text payload. The editor regression covers ordinary text, a literal formatting marker, paragraph breaks, a selection, undo, redo, and end of file.

The release workflow can build a commit on the working branch, verify the installers, and publish before main advances. FreeBSD 15 uses package revision 4.0_3 so installations of 4.0_2 can upgrade. The OpenBSD port now targets 4.0 and installs the format reference, current maintenance guide, and Unicode notice. The repository documentation directive adds the standard README footer. Alfredo’s working rules now call for one agent unless he directs otherwise.

Native release testing exposed a Windows header problem and integration scenarios that still assumed the version 3 editor. Declare the C parser’s linkage inside `src/crumb.h` after including GLib. The Windows GLib headers also declare C++ templates. Keep the Wayland and KDE keyboard checks aligned with the actual saved UTF-8 bytes, including terminal newlines and space runs being edited. The Wayland test sets its own one-second save interval and exercises the physical Delete key. The desktop appearance audit uses all six Pretty Text heading styles, the current bookmark shortcut, and pending edits in a disposable legacy manuscript for the four reload confirmations. In standalone navigation tests, activate the owner after a native popup closes and check which widget actually receives focus. Compare raw line metrics against Qt’s native plain editor on the same platform. Fonts may use a fallback face for the U+2501 heading marker. Read embedded Help documents in text mode so headings and links behave identically in CRLF and LF checkouts. The format viewer preserves every line of the logical document.

On December 2, 2026, the FreeBSD 15 development package advanced to revision 4.0_2. The formatted editor began sizing empty titles immediately and treating the lines beside them consistently whether empty or populated. Settings gained a final Title spacing tab and the Names tab became Terms. The toolbar gained the I checkbox, selected rules gained a four-pixel highlight on each side, and both term lists gained direct right-click actions and direct-add shortcuts. The README and its offline Help now put installation and everyday use first and collect the technical material in a final Nerd Section. The rules at the time permitted multiple agents and required visible feedback for automatic work. The [version 4 decision table](#version-4-development-guide) identifies the implementation and regression coverage.

On November 30, 2026, version 4 introduced Pretty Text, file-specific title spacing, direct source editing, automatic list recalculation, legacy translation and revised writing tools. See the [version 4 decision record](#version-4-development-guide) and [release notes](packaging/release/changes/4.0.md).

The dates are commit dates. The linked revisions locate each milestone in Git history.

| Date | Revision | Change |
| --- | --- | --- |
| 2026-11-20 | [Initial editor](https://github.com/AlfredoLlaquet/crumbwriter/commit/3b6e0df0e7b8a6f76d33240dcca8d8bf7be46daa) | Established the FreeBSD GTK writing window and the C parser for numbered, single-line crumbs. |
| 2026-11-20 | [1.1–1.4](https://github.com/AlfredoLlaquet/crumbwriter/commit/ecdf4105529262384a7f95989cae08ecc726f603) | Added cursor-based search, crumb and file navigation, resize and focus fixes, the current-crumb band and automatic manuscript spacing. |
| 2026-11-21 | [2.0](https://github.com/AlfredoLlaquet/crumbwriter/commit/b4294768a7f80d280537f0219f3710e5151e73f5) | Moved the writing window to Qt 6 and added single-instance activation, keyboard navigation, bookmarks and background saves. |
| 2026-11-21 | [2.1–2.2](https://github.com/AlfredoLlaquet/crumbwriter/commit/07707525cdb15d5a0b4258f46c2e8abbdf445199) | Added spelling, alias lists, daily counts and writing shortcuts, followed by live vi-style selection and grouped undo. |
| 2026-11-22 | [2.3](https://github.com/AlfredoLlaquet/crumbwriter/commit/79daafa1bbb380b143abe87a809728c056a40f8e) | Added Generic-mode paragraph manuscripts, a title outline and keyboard navigation between writing panels. |
| 2026-11-22 | [2.4](https://github.com/AlfredoLlaquet/crumbwriter/commit/c4382d9196bf2cd49cb53e306fb18b4256b3e811) | Added Windows and macOS builds, native installers, dependency source collection and signed release records. |
| 2026-11-22 | [2.5–2.5.1](https://github.com/AlfredoLlaquet/crumbwriter/commit/ec92c550babbb52d34b7c4872b3fecc4c1b91d48) | Added the symbol picker, interactive alias tools and saved layouts, then refined native themes, file dialogs and icon visibility. |
| 2026-11-24 | [2.6](https://github.com/AlfredoLlaquet/crumbwriter/commit/b2f66bf7fad86600d74f2cd12f5dd4bd0adf1026) | Added marked prose headings, writing references and native Unix packages. Preserved writing position, bookmarks and daily count through normalized saves. |
| 2026-11-25 | [3.0](https://github.com/AlfredoLlaquet/crumbwriter/commit/b7f132846d4945316f5bb4f9c4f714ee53ccf1c2) | Added document tabs, four heading levels, list continuation, guillemet italics, startup-backup comparison and versioned packages including FreeBSD 14. |
| 2026-11-27 | [3.1](https://github.com/AlfredoLlaquet/crumbwriter/commit/27e44e0c7b24dc1fc2d5408bb7cfa0ad8e5ce5cf) | Added the menu bar, import/export, session restoration, offline Help and licenses, and the native OpenBSD 8.0 package. |
| 2026-11-27 | [3.2](https://github.com/AlfredoLlaquet/crumbwriter/commit/fa00a5fab9ef48efbc191d9d213ff4f901755eec) | Folded confirmed heading markers out of the writing area, supported choosing which alias to insert, and restored editor focus after native popups. |
| 2026-11-28 | [3.3](https://github.com/AlfredoLlaquet/crumbwriter/commit/35601440090a6f804d2ea12e1f353284179ac13a) | Made the first-line Main Title explicit and accepted both key events and input-method commits for the Style and Merriam-Webster shortcuts. |
| 2026-11-30 | Documentation migration on the working branch | Created the branch from 3.3, integrated the technical manual from `CrumbWriter.txt` here, expanded the file map, and replaced the former root instructions with the required pointer. Updated the reader guide, installation rules, package checks and OpenBSD distfile metadata for the new manual. |
| 2026-11-30 | [Crumb Writer 4.0 and Pretty Text](https://github.com/AlfredoLlaquet/crumbwriter/commit/729a73fcdc50a3bcd5fb2106f81344460cb51e40) | Built the FreeBSD 15 amd64 test package from this commit. Native tests covered a clean install on 15.0, an upgrade from 4.0 on 15.1, and the installed editing shortcuts on both systems. The subsequent Makefile fix links the standalone bookmark test against the same conversion code the application uses. |

The migration check compared the rendered guide with all 36 original headings and all 26 command, data and reference blocks outside the former abbreviated file map. The expanded map accounted for each of the 239 tracked files. Both required texts were checked verbatim.

## Version 4 development guide

Crumb Writer 4 is the inaugural Pretty Text edition. The [README](README.md) describes the current controls. The [technical specification](docs/Pretty-Text-Format.txt) defines the UTF-8 source format. The version 3.3 guide and its operational examples below document the earlier edition and explain the files that the migration must read.

Development is version `4.1.3`. The published 4.0 FreeBSD 15 package uses `4.0_3` so it upgrades all development builds through `4.0_2`. FreeBSD 14 uses `4.0`.

The previous FreeBSD revision `4.0_1` had SHA-256 `ec79b27e3dab41553a61fbd438d4b1f82626be7c9e3a6cc9447e220f8df0e973`. FreeBSD 15.0 ran it with Qt 6.9.3 and 15.1 ran the same bytes with Qt 6.11.2. That upgrade preserved an existing manuscript and its companion files byte for byte. When changing bookmark conversion, run the standalone `make tests/qt/test-bookmarks` target as well as the CMake tests. Its link list must include the format companion, the Pretty Text parser and the C manuscript parser.

| Decision | Consequence for implementation and verification |
| --- | --- |
| The manuscript must be readable in a word-wrapped plain text editor. | Keep each heading on its own single line with its exact prefix. Support any number of Main Titles at any position, all five numbered levels, nested emphasis, and whole-line dividers. Use the same parser in the writing view, navigation, search and rich export. |
| Writers may edit the literal source. | Show pretty text uses one monospaced font, native wrapping and literal selection, clipboard and search. A raw edit preserves tabs, spaces, punctuation and blank lines. A view change must preserve undo history. |
| Spacing belongs to the writer. | Store the settings once per account in application preferences. Three Generic blank-line font heights default to 60% of the regular writing font. Crumb mode has one visual paragraph gap at 25% of regular text height. In Generic mode the default Enter inserts two actual breaks, including when splitting a title. The option can be disabled. |
| A title is a real paragraph as soon as its style is chosen. | Save the complete prefix and separator even with zero words. The delimiter distinguishes an empty Title 1 from a literal lone em dash. A Regular Text → title change inserts a real paragraph on each enabled side in the same edit. Reuse an empty preceding paragraph only when it immediately follows another title. Changing title levels or reverting to Regular Text preserves existing lines. Review [source recognition](src/qt/prettytext.h), [editor layout and caret](src/qt/manuscripteditor.cpp), [keyboard input](src/qt/editorinput.cpp), and the [format reference](docs/Pretty-Text-Format.txt). |
| Title-side spacing follows adjacency and each side’s enable flag. | On a shared regular line use the lower title’s enabled before height, then the upper title’s enabled after height. Apply the corresponding size and red writing color when the line contains words. Paint the red hint only on an active empty title-side line outside composition and literal editing. Keep tables at their own metrics. With automatic blank lines off, Enter at the end of a title can move into its existing after line. Give the same percentages to the DOCX paragraph mark, ODT paragraph style and HTML paragraph in both views. [Title spacing](tests/qt/test-titlespacing.cpp) · [Title workflows](tests/qt/test-titleworkflow.cpp) · [Interchange](tests/qt/test-interchange.cpp) |
| Writers can reach formatting and term operations at their normal points of use. | Keep Writing, Terms, Generic mode and Crumb mode in this order. Writing arranges its checkboxes in two columns. Smart lists and Number titles in smart lists share the Generic page. Apply and OK save the mode settings across open documents. Ctrl+Shift+C/R selects the inserted term or existing alias and scrolls it into view at the top while keeping typing focus. Title jumps align the first wrapped line at the top. [Settings](src/qt/preferences.cpp) · [Term panels](src/qt/synonympanel.cpp) · [Navigation](src/qt/navigation.cpp) |
| Automatic operations need feedback while they run, even when they finish quickly. | Show the filename in the existing status footer for open, import and export. Report the tab number and total during session restoration and the scope on explicit list recalculation. Restore the prior status afterward. Review [main window](src/qt/mainwindow.cpp), [tabs](src/qt/manuscripttabs.cpp), [session restoration](src/qt/workspacestate.cpp), and [commands](src/qt/windowcommands.cpp). |
| GitHub readers and Help readers should find the same material offline. | Preserve README heading anchors, including nested technical topics. Run the independent [documentation structure and release-download checks](tests/test-release-assets.py) and [Qt Help navigation checks](tests/qt/test-release31.cpp). |
| The writer can explicitly open a manuscript from an earlier edition. | Normal Open reads Pretty Text. File → Open As handles explicit legacy translation, converting headings and emphasis in memory and mapping bookmark positions. An ordinary save publishes a recoverable conversion. Save As preserves the original and carries its authored companion data. |
| Numbering and punctuation are editing aids. | Suggestions stay outside the source until accepted. Preserve explicit restarts and inherited numbering while skipping any number of intervening blank lines. Group the original edit and any renumbering in one undo step. Inside a table use the logical paragraphs in the active column, including the other lines of the current cell. |
| Typing remains responsive while saving. | Begin the timer on the first unsaved edit and capture consistent revisions for the background worker. Defaults are 300 seconds and deletion copying off. Verify key-to-paint latency on a manuscript of at least 25,000 paragraphs. |
| A public FreeBSD package must upgrade the development packages already installed. | Set release revisions in [assets.py](packaging/release/assets.py). The [native builder](packaging/unix/build.py) records the same revision in the filename and the package manifest. The [install test](packaging/unix/test-install.sh) installs an earlier package, upgrades it, checks the installed version and personal files, and removes the editor. For FreeBSD 15, the public 4.1.3 package upgrades 4.1.3_2 to 4.1.3_3. |
| An OpenBSD port identifies a specific published distfile. | Keep DISTNAME, SITES, distinfo, and PLIST together for that source archive. Generate the checksum from the release checkout and preserve it when changing the README after publication. The port installs BETTER_AGENTS.md, Pretty-Text-Format.txt, and unicode-LICENSE.txt. |

### Pretty Text tables

The **Table** menu is available in Generic mode. Insert Table asks for row and column counts, border style and total width in character positions, initially 120. Fine, thick and double use matching strokes throughout. Mixed uses a thick outside frame with fine internal rules. Reserve one space on each side of the writable text. For C columns, the total width equals the sum of their text widths plus 3C + 1. A one-character column therefore has three positions inside the rails. Divide the initial available width evenly, distributing leftover positions deterministically. Each row grows to its tallest wrapped cell. Measure grapheme clusters in display positions so combining marks and wide emoji keep the rails aligned. [Grid model and parser](src/qt/prettytable.cpp) · [Format reference](docs/Pretty-Text-Format.txt)

Add or Delete Row and Add or Delete Column operate on the active cell. Change Table Width adjusts the columns to fit. Change Column Width takes a text width and distributes the remaining room among the other columns. A one-column table adjusts its total width to fit that column. If a column or wide character cannot fit, report the reason and preserve the source. Delete Table removes the grid. Change Table to Normal Text keeps each row’s contents in reading order. Both operations support Undo. Recover a damaged grid when the parser can account for the original cells and their contents. An ambiguous set of lines remains ordinary source text. [Table menu](src/qt/tablecommands.cpp) · [Parser tests](tests/qt/test-prettytable.cpp) · [Menu tests](tests/qt/test-tablecommands.cpp)

In the writing view, Tab and Shift+Tab traverse cells in reading order. Arrows move through the text and continue into the adjoining cell at its boundary. Enter creates paragraphs inside a cell. Title styles and dividers are unavailable there. Smart lists read the active column independently of its neighbors. Each cell shapes its visible text, emphasis and intentional paragraph breaks using the selected writing font and device. Derive screen wraps, row height, keyboard and mouse positions, input-method rectangles, and selection paint from this screen layout. Use the character-grid mapping solely to translate logical cell offsets for storage and commands. Paint the active row from border to border, including empty cells. Keep a visit’s logical row, last cell and offset when rewrapping. Preview real cell words in reading order. An empty visited row has an explicit label. The width commands edit the manuscript’s character grid. Pretty Text view gives direct access to every border, space and line break. [Editing and movement](src/qt/editortable.cpp) · [Border painting](src/qt/tableview.cpp) · [Editor tests](tests/qt/test-tableediting.cpp)

Export native tables in Word, OpenDocument and HTML, draw the cells on PDF pages and place the grid in a fenced block for Markdown. Plain and fixed-width text exports preserve the literal grid, including padding. Recognize tables before fixed-column detection or prose reflow. [Document conversion](src/qt/documentformats.cpp) · [Formatted tables](src/qt/formattables.cpp) · [Office tables](src/qt/officetables.cpp) · [Export tests](tests/qt/test-tableexports.cpp)

### Reproducing the version 4 checks

Run `make check` with a Qt display and the supported English dictionaries installed. The dedicated `tests/qt/test-prettytext` executable uses actual editor keystrokes, temporary manuscript and companion files, and offline format conversions. It exercises all six title styles, both emphasis nesting orders, stacked rules, automatic list restarts and inherited numbering, literal source saves, bookmark relocation, interrupted conversion and DOCX, ODT and HTML round trips. Run from the repository root so the test can compare the embedded format reference to the distributed file.

For title changes, exercise a fresh tab, existing prose, top and bottom of the file, all six heading styles, and long wrapped text. Cross all four before/after insertion choices with empty and populated titles. Verify the 48 style cases and 40 neighboring-title cases. Check both choices for automatic blank lines. Read the actual saved UTF-8 bytes after editing, undo, redo, switching views, and reopening. Test one shared line with just the upper side enabled, just the lower side enabled, both enabled, and neither. Repeat with text in that line. Independently check term actions from both lists, with focus elsewhere, hidden panels, and synonyms. Check both formatting checkboxes together and apart, selected rules, and the offline Help links through the normal controls.

The [source parser](src/qt/prettytext.cpp) reads one paragraph at a time and maps visible characters to offsets in the original Qt string. Formatted search, clipboard, and emphasis commands need those mappings. A divider occupies a physical paragraph. The writing view can paint one stroke for it while the raw view selects any of its 25 characters. Keep ordinary cursor movement, raw IME commits, and the two-step formatting shortcuts covered by editor tests.

The [list engine](src/qt/genericlist.cpp) records membership before a structural edit, when the difference between a restart and an impending gap is still known. Follow a list across blank lines until ordinary text or another list changes the scope. Settings are applied by the [preferences dialog](src/qt/preferences.cpp) to every open [manuscript session](src/qt/manuscriptsession.cpp). Check inactive tabs, closing and reopening Settings and starting a second instance with the same preference store. [Settings regression](tests/qt/test-manuscriptoptions.cpp)

The [manuscript model](src/qt/crumbmodel.cpp) captures a revision-stable list of one shared Qt string per physical paragraph. The [native worker](src/qt/documentstore.cpp) joins and validates the snapshot, encodes UTF-8 and writes it while the writer continues typing. For Save As and explicit legacy conversion, the [companion transaction](src/qt/formatcompanion.cpp) records old and new manuscript fingerprints and the authored sidecar changes in `.companions-pending`. An interrupted write resumes under the same `.companions-write.lock`. Check for conflicts before updating bookmarks, names or dictionary data, and retain the original files after a failed conversion or copy.

The [offline Help browser](src/qt/helpwindow.cpp) builds its topics from the bundled README. Its home and table of contents open the exact format reference directly inside the program. Find and Copy in the format viewer operate on the literal source characters. Test it with `test-release31` and compare the bytes in the Qt resource and in the installed document. For the FreeBSD package, check the project, MyThes, BSD first, and Unicode notices under `/usr/local/share/doc/crumbwriter` and verify the word data supplied by its package dependencies.

For typing latency, run `tests/qt/test-resize --typing` with the Makefile build, or `./test-resize --typing` from the CMake build directory. The test measures from scheduled key delivery to completion of Qt painting, including late delivery. It reports input handling, time waiting for paint, painting, snapshot capture, and individual pauses above 100 ms.

On November 30, 2026, the reference run used Qt 6.8.2 with its offscreen platform on Debian 13 x86-64, kernel 6.18.57, in a 900 × 620 writing window. Each of 25,000 paragraphs contained 653 UTF-8 bytes. Each table cell gives the 95th-percentile delay in milliseconds from 300 letters and spaces typed at that position. The second run introduced a 350 ms delay in the storage worker whenever it wrote the manuscript.

| Live save interval | Regular I/O, middle | Regular I/O, end | Delayed I/O, middle | Delayed I/O, end |
| --- | ---: | ---: | ---: | ---: |
| Off | 4.75 | 8.71 | 8.56 | 5.64 |
| 1 second | 4.42 | 5.44 | 5.22 | 6.82 |
| 300 seconds | 6.70 | 4.89 | 8.84 | 5.66 |

All 3,600 keys arrived with their expected caret positions. The largest end-of-paragraph disadvantage was 3.96 ms. Twelve writes received the injected delay, with 286 keys delivered while those writes were active. The 300-second setting did not expire during the samples. Four individual pauses exceeded 100 ms, all while no save was active. In the regular run these were 114.18 ms at the end with saving off and 107.81 ms in the middle at 300 seconds. In the delayed-I/O run they were 129.54 ms and 107.08 ms, both in the middle at 300 seconds.

### Source files introduced in version 4

| File | Purpose |
| --- | --- |
| [docs/Pretty-Text-Format.txt](docs/Pretty-Text-Format.txt) | The normative format and editor recommendations, distributed verbatim in offline Help and installed documentation. |
| [data/hidden-syntax.ttf](data/hidden-syntax.ttf) | Original zero-advance font used for hidden source characters in the formatted editor. |
| [src/qt/prettytext.h](src/qt/prettytext.h) and [prettytext.cpp](src/qt/prettytext.cpp) | Heading and divider recognition, emphasis parsing, visible characters and mappings back to the source. |
| [src/qt/writingspacing.h](src/qt/writingspacing.h) | Defines the application-wide Generic title and ordinary blank percentages, automatic blank-line setting, and Crumb paragraph gap. |
| [src/qt/formatcompanion.h](src/qt/formatcompanion.h) and [formatcompanion.cpp](src/qt/formatcompanion.cpp) | Converts earlier formats on explicit request, maps bookmarks and recovers interrupted manuscript and companion transactions. |
| [src/qt/textimport.cpp](src/qt/textimport.cpp) | Encoding and fixed-width detection, logical paragraphs, and underlined headings for text import. |
| [tests/qt/test-prettytext.cpp](tests/qt/test-prettytext.cpp) | Editor, persistence, migration, import, export and format-reference regression cases for version 4. |
| [tests/qt/test-prettyediting.cpp](tests/qt/test-prettyediting.cpp) | Exercises formatted and literal editing, including forward Delete with both keyboard event payloads, paragraph joins, selection, undo, emphasis, dividers, and hidden characters. |
| [tests/qt/test-smartlists.cpp](tests/qt/test-smartlists.cpp) | Exercises the editor’s body lists and numbered headings through edits that split, join, restart, or move items. |
| [tests/qt/test-titlespacing.cpp](tests/qt/test-titlespacing.cpp) | Checks physical title blanks, red hints, percentage-based font metrics and Crumb paragraph gaps, plus safe explicit conversion and Save As. |
| [tests/qt/test-titleworkflow.cpp](tests/qt/test-titleworkflow.cpp) | Drives formatting from the window and editor, including title creation, visible line and caret sizes, adjacent titles, and persistence across edits. |
| [tests/qt/test-interchange.cpp](tests/qt/test-interchange.cpp) | Checks encoding detection, fixed-column reflow, structure recognition, and fidelity of imported and exported text. |
| [tests/qt/test-writingcommands.cpp](tests/qt/test-writingcommands.cpp) | Exercises window actions, raw formatting controls, searching and replacing visible text, character and dictionary additions, and per-manuscript genre order. |
| [packaging/release/changes/4.0.md](packaging/release/changes/4.0.md) | Version-specific notes, FreeBSD upgrade instructions, and the public package revision. |

## Version 3.3 implementation guide

### Menus, writing tools and editing

windowcommands.cpp builds File, Edit, View, Format, Navigate, Tools, Window
and Help, retaining the writing toolbar. formattingtoolbar.cpp synchronizes
Font, size and Style with the active document. Separate layout groups keep six
logical pixels between each label and control and extra space before Style. In Generic mode the first
line offers Main Title or Regular Text. Subsequent lines offer Regular Text
or Title 1 through Title 4. Use Ctrl+Shift+K followed by M, 0 or 1–4. Both
M and 1 apply Main Title on line one. ManuscriptOptions writes or removes
the heading marker as one undoable edit. The manuscript text carries the style.
manuscriptcommands.cpp handles both Style and Merriam-Webster choices for
the active session. It accepts a Qt keypress or an input-method commit before
the manuscript processes text. Preedit and modifier releases leave the choice
pending. Escape, switching tabs or leaving the editor cancels it. Background
saves and status updates preserve the prompt.
In normal view heading-marker rows and on-screen heading underlines are
hidden. manuscripteditor.cpp folds each confirmed marker as a zero-height
QTextBlock with no cursor stop. manuscripttext.cpp maps visible text offsets
to manuscript offsets for search, clipboard and edits across paragraph breaks.
The underlying text keeps every marker for saving, undo and markup view.
Ctrl+Shift+F9 reveals the markers. editorviewport.cpp measures the shaped
title and scales the repeated marker glyphs to its displayed width.

Generic mode initially hides Characters. View > Characters remembers a choice
in each mode. Recurring is independent. Right-clicking a list entry selects
the clicked row and opens its applicable commands. Ctrl+. uses SpellCheck's
word-at-caret lookup and offers Hunspell suggestions for that occurrence.
F8 retains the normal spelling review. The dictionary actually loaded is en_US.
editorinput.cpp preserves a run of inter-word spaces during an edit and
normalizes it when the caret leaves. Ctrl+Left/Right stop on both sides of an
em dash connecting words. genericlist.cpp records a generated prefix so an
explicitly typed or pasted marker can replace the proposal once.

### Documents and sessions

File > New File, Window > New Tab and Ctrl+T focus a blank untitled tab in
the current window. The + button and a double-click on unused tab space
run the same command. Opening a tab restores keyboard focus after a menu
closes. workspacestate.cpp records tab order, active tab, named file
or private recovery path, selection and scroll in the local settings.
application.cpp restores windows on cold start; documents supplied on the
command line still activate their own tabs. A missing file produces a notice.
Closing through File > Quit preserves windows together. Keeping an untitled
draft waits for its latest text and companions. Explicitly discarding it
removes its recovery record.

File > Import makes a new editable untitled manuscript. fileconversion.cpp
owns the dialogs and encoding preview. documentformats.cpp handles strict
GLib character conversion, fixed-width text, PDF and Qt document formats.
officeformats.cpp reads Office XML directly from ZIP entries, writes Word
paragraph styles and emits ODT with conventional ZIP headers so desktop
readers can recognize its media type and open its contents.
rtfimport.cpp reads RTF and pdfimport-macos.mm uses system PDFKit. BSD and
Linux run pdftotext. Windows launches its separate Poppler C++ helper in the
application directory so that Poppler can find its maps by relative paths,
including when the installation directory contains non-ASCII characters. Scans need OCR. PDF export lays out the manuscript on printable pages without
adding running page numbers to the writer's text. formatprose.cpp
translates the editor's heading levels, body type and italics into formatted
copies. File > Export supports DOCX, ODT, PDF, HTML and plain text in a chosen
encoding. The 80-column option wraps text and doubles a single space after a
period. Export uses a temporary file and commits only on success.

### Help, licenses and packaging

Help > Crumb Writer Help reads the embedded README by topic. Help > Licenses
includes the project license, component credits, Unicode and artwork notices
and the original notices installed alongside bundled tools and data. NOTICE.md
identifies the distinct terms for Hunspell, SCOWL, MyThes, WordNet, Qt, GLib,
libarchive and Poppler. The external PDF reader takes a file handle opened by Qt,
so Unicode manuscript paths reach the converter on all supported Windows systems. Windows staging checks ownership of each bundled
binary and collects its notices and matching source. macOS collects the
deployed Qt frameworks and Homebrew dylibs, including the exact libarchive
keg used for Office document conversion. The universal app merges each dylib
under its ABI install name so that each CPU can use its own patch release. The native build uses its read-only GitHub token for formula-history requests.
For locally cached Homebrew bottles,
match the installed recipe to its published revision before archiving tap
patches. Windows also includes the original Inno Setup license. The release publishes matching
sources, recipes and checksums. The project Unlicense applies to original work.

The OpenBSD 8.0 amd64 release uses the native ports tree. The port lives in
packaging/openbsd/port. Its source distfile includes the tracked project
sources and pinned US English word data with original notices. Before a
release, stage the final files in Git and run this command at the repository
root to update the ports checksum:

```text
python3 packaging/openbsd/dist.py --update-distinfo /tmp/crumbwriter-dist
```

For a development checkout, use its locally generated archive together with its port and distinfo.
The published 3.3 source archive and checksum belong to the tagged revision.

The OpenBSD job verifies the 8.0 ports archive with signify, builds the
native package with make package after installing its signed build and runtime
dependencies from the matching 8.0 release package repository. The installed
editor is exercised in a fresh 8.0 VM with the usual signed stable updates. See README for installation and compilation commands.

## Source map and maintenance notes

For manuscript syntax and examples see “Writing novels and other prose in
Generic mode” below and README.md. The searchable F1 guide lists commands
by task. File formats, dependencies, publication and desktop checks follow
the writing reference. [AGENTS.md](AGENTS.md) points to this document for every repository change.

README.md opens with the writing experience. Generic mode comes first, with
examples of headings, italics, lists, word lookup, and tracking names across
a document. The companion-file table uses Harbor.txt to show what to copy
when moving to another computer. “Write your own crumbs” introduces the form
to new writers. Alfredo’s collection and its Crumb Reader at TheCrumbs.org
show how a plain text file can become a published work.

In the reader guide, use “document” for an open work, “plain text file” for
what is saved, “writing area” for the editor, and “cursor” for the typing
position. Use literary terms where they fit the example and keep names such
as Manuscript Dictionary and Manuscript Statistics
when directing readers to those windows. The README’s “Plain text file
format” section covers the shared encoding, file lines, and mode detection.
When editing the guide, check its heading links, examples, and companion
filenames. tests/test-release-assets.py checks the versioned download links.

* MainWindow and manuscripttabs.cpp manage windows, tab order, path reuse,
  close confirmation and reopening. ManuscriptSession owns one editor, its
  store and its search, navigation, spelling, bookmark and companion tools.
  The window shows the active session’s controls. Duplicate detection covers
  the named document and its live private recovery draft. ManuscriptPath
  compares the filesystem identity of existing targets, including aliases,
  and normalized destinations for prospective saves. Unrelated missing files
  each take their own error path. Resetting the layout
  restores the default sort for every open tab’s Titles or Genres panel.
  Move Tab to New Window
  moves the live session. It preserves undo and outstanding background work.
  Shared panel typography follows the application font independently of the
  manuscript font. Closing a file picker returns the keyboard to its editor.
  Ctrl+T opens a blank tab, Ctrl+O opens a file, Ctrl+Tab and Ctrl+Shift+Tab
  cycle in display order, Ctrl+F4 closes and Ctrl+Shift+T reopens. Ctrl+N
  appends text, Ctrl+W erases a word and Alt+W closes a window.

* manuscriptoptions.cpp shares TextCompanion’s lock, baseline check and
  atomic write. A manuscript named Harbor.txt can use Harbor.txt.config,
  a UTF-8 key=value file. The retired literal-guillemets key is consulted only when translating pre-4.0 emphasis.
  The legacy disable-general-title setting has no effect. Blank lines, comments
  and unknown keys are preserved on ordinary edits. Opening defaults creates
  no file. Save As and draft handling keep options beside the relevant text.
  In a Pretty Text manuscript, guillemets always follow the format specification.

* genericparagraph.h and CrumbModel own marker recognition, heading levels,
  provisional rows, counts and the outline. TitleOutline presents hierarchy
  or alphabetical results. The legacy guillemetmarkup.h pairs marks within one physical
  paragraph. guillemetediting.cpp implements Ctrl+K and exact wrap/unwrap.
  ManuscriptEditor reveals the literal signs at the caret, preserves the raw
  UTF-8 text in selections and saves, and keeps presentation out of undo.

* genericlist.cpp recognizes editable prefixes when starting a new paragraph.
  It preserves delimiters and case, advances decimal components separately,
  and distinguishes Roman sequences from alphabetic ones using neighboring
  items. Explicit Continue List (Ctrl+Shift+Enter) resolves an ambiguous
  first item. An empty generated prefix can be removed with Backspace or
  ended with Enter. Pasting and loading existing text preserve its numbering.
  wordselection.cpp supplies shared boundaries for mouse and keyboard word
  selection. In “notwithstanding—not” the em dash has its own selection.

* CrumbTitleLabel reserves two wrapped rows in the current-crumb panel.
  Enter on the focused label opens its full text. Navigation records new
  writing as it is created and updates the displayed title as typing proceeds.
  Generic mode puts its daily number immediately under the label. Crumb mode
  leaves room after the daily count. SynonymWriting blends the preview at
  30% normal foreground over the actual paragraph background. Genre names
  participate in spelling exemptions as complete phrases in Crumb mode.

* backupcomparison.cpp opens a read-only comparison of the active editor
  with its DocumentStore startup backup. Unique matching paragraphs anchor
  large passages. Short spans use an exact longest-common-subsequence match.
  A very large repetitive rewrite can appear as one changed passage. The
  before/after views read complete paragraphs. F3, Shift+F3, and F5 navigate
  and refresh. The comparison never writes to either manuscript or backup.
  Its two labeled columns participate in the shared layout manager. Settings
  travel with private recovery drafts, including checkpoints of failed named
  saves. Successful promotion or deliberate discard cleans up the private copy.
  The package smoke check decodes the actual bundled badge and reads its CC0
  dedication. Native packages also ship a separate human-readable notice.

* The BSD first artwork comes from github.com/AlfredoLlaquet/bsd-first.
  README.md uses the official SVG. The About dialog embeds an offline PNG
  derived from the official image against a light background. Its button
  supports Alt+B. The badge’s CC0 dedication is in data/bsd-first-LICENSE.
  packaging/release/assets.py names the eight versioned installers, including OpenBSD. Changing
  a version requires updating the literal versioned links in README.md.
  tests/test-release-assets.py verifies those links, release-note filenames
  and checksums, including corresponding sources that span several files.
  A version-specific changelog in packaging/release/changes supplies the
  reader-facing release summary. The Krohnkite check opens a second window
  explicitly before measuring tiles; opening additional files exercises
  tabs in the same native window. The Windows and macOS install tests
  check OS window identity and frame through subsequent file-open events.
  The conflict-dialog audit discards its disposable changes explicitly before
  restoring the original file, exercising the same pending-save prompt as a writer.

For a change to a control or window, exercise its real keyboard and mouse
entry points, inspect a light and a dark capture on the affected native
platforms, correct defects and repeat the focused views. Shared controls
also require cross-platform checks. Version 3.0 introduced the tab strip, active
panel switching, the full crumb title, Manuscript Settings, the backup
comparison, About artwork and new markup views to this review. Exercise
resize and scrolling on a 25,092-crumb file, reload older hyphen manuscripts
and run the settings/backup tests before publishing.

## Build, update and launch

Crumb Writer is a C++17 and Qt 6 desktop editor for FreeBSD 15.x and 14.x,
OpenBSD 8.0, Linux, Windows and macOS. Qt uses the available graphical platform. A single source tree handles
the manuscript, keyboard, search, spelling and windows on these systems.
Qt Widgets provides the writing interface. Qt Network handles local activation.
The C parser and disk modules use GLib/GIO. GLib also provides the PCRE
search interface. FreeBSD's base C and C++ compilers and make build the
program. The qt6-base package supplies Qt Widgets, Qt Network and the rcc
tool that embeds the application icon. The Makefile locates them through
pkg-config, supplied by pkgconf.

### Installing the FreeBSD and Linux release packages

Install the FreeBSD 15.1 amd64 release package as root with `pkg install ./crumbwriter-4.1.3_3-FreeBSD-15-amd64.pkg`. This upgrades the revision 2 development package. [Reader installation guide](README.md) · [FreeBSD package lifecycle](packaging/unix/test-install.sh)

Linux releases use one x86_64 Flatpak. Install the downloaded bundle with `flatpak install --user ./CrumbWriter-4.1.3-Linux-x86_64.flatpak` and launch it with `flatpak run org.thecrumbs.CrumbWriter`. This model replaces separate Ubuntu and Debian downloads. Preserve version-specific filenames and checksums for releases already published. [Release filenames](packaging/release/assets.py) · [Flatpak recipe](packaging/flatpak/org.thecrumbs.CrumbWriter.json)

### First installation on Windows and macOS

The README has a direct download link for each platform. The current
release, source, checksums and version-specific license are available at
https://github.com/AlfredoLlaquet/crumbwriter/releases/latest

Windows 10 version 1903 or later and Windows 11 use
CrumbWriter-3.3-Windows-x64-Setup.exe on x64 computers. Run Setup as the
desktop account. View License opens the notice during installation.
Start Crumb Writer from the Start menu or its optional desktop shortcut.
Setup can also add Crumb Writer to Explorer's Open With for plain-text
files while preserving the current default. Keep the manuscript and
companion files together in a personal folder.
To update, close Crumb Writer and run the new installer. To remove the
program, use Settings > Apps > Installed apps (Apps & features on Windows
10). Personal settings, manuscripts, backups and companion files survive
an update or uninstall.

macOS 15 or later uses CrumbWriter-3.3-macOS-Universal.dmg on both Apple
silicon and Intel. Open the disk image, drag Crumb Writer to Applications,
eject the image and open Crumb Writer from Applications. From the keyboard
in Finder, select Crumb Writer, press Command+C, press Command+Shift+A to
open Applications, then press Command+V. To update, quit the editor and
replace its application in Applications. To uninstall, move the app to Trash.
Personal manuscripts and their companion files live outside the app.

### Verify a download

Use the filenames from the corresponding published release. Every public installer has a signed GitHub build record (an artifact
attestation). In its download directory, a signed-in GitHub CLI can identify
the workflow and source revision that produced this exact file.

```text
gh attestation verify CrumbWriter-4.1.3-Linux-x86_64.flatpak --repo AlfredoLlaquet/crumbwriter
gh attestation verify crumbwriter-3.3-FreeBSD-15-amd64.pkg --repo AlfredoLlaquet/crumbwriter
gh attestation verify CrumbWriter-3.3-Windows-x64-Setup.exe --repo AlfredoLlaquet/crumbwriter
gh attestation verify CrumbWriter-3.3-macOS-Universal.dmg --repo AlfredoLlaquet/crumbwriter
```

Use the command for the file downloaded. For a SHA-256 check, compare
the output of the corresponding command with SHA256SUMS on the same release.

```text
Get-FileHash .\CrumbWriter-3.3-Windows-x64-Setup.exe -Algorithm SHA256
shasum -a 256 CrumbWriter-3.3-macOS-Universal.dmg
sha256sum CrumbWriter-4.1.3-Linux-x86_64.flatpak
sha256 -q crumbwriter-3.3-FreeBSD-15-amd64.pkg
```

The Windows installer has no Windows publisher certificate. SmartScreen
can display an unfamiliar-app or unknown-publisher warning. After verifying
the file, More info > Run anyway proceeds when allowed by local policy.
The Mac application is ad hoc signed and distributed without Apple
notarization. If Gatekeeper blocks the first launch of the verified app,
try opening it once, then go to System Settings > Privacy & Security and
choose Open Anyway for Crumb Writer. This is a per-app exception.

```text
Microsoft     https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation
Apple         https://support.apple.com/en-us/102445
Verification  https://cli.github.com/manual/gh_attestation_verify
```

### License and warranty

Crumb Writer’s original code is dedicated to the public domain. Anyone may
use, copy, modify, sell, or redistribute it. The software is provided “as
is,” without warranty. To the fullest extent permitted by applicable law,
the authors disclaim liability for claims or damages arising from its use.
This dedication applies only to the editor. Writers retain their rights to
their manuscripts.

LICENSE at the repository root contains the full Unlicense. Each release
links to the license at its source tag. The Windows installation places
LICENSE beside this manual. The Mac app carries both under Contents/Resources.
Both packages include a third-party directory with the separate terms for
the libraries and US spelling dictionary. Start with third-party/README.txt.
The file third-party/sources.txt identifies the originating packages and
versions. Each release offers matching library sources and build recipes
alongside the installers. On FreeBSD and Linux, make install
places LICENSE and this manual under PREFIX/share/doc/crumbwriter. In About,
View License displays the full license offline. The button also works when
running a locally built copy, since Qt embeds the original LICENSE text.

### First installation on FreeBSD

On a FreeBSD 14.x or 15.x desktop, install the packages as root.

```text
pkg install git pkgconf glib qt6-base hunspell en-hunspell en-mythes poppler-utils
```

Get the source as the desktop account.

```text
git clone https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
```

From that checkout, run the following command as root.

```text
make install
```

This builds and installs the executable, desktop launcher, icons, license
and this manual under /usr/local. Open the Plasma application launcher, type Crumb
Writer and press Enter. Compiling first with make as the desktop account
allows the administrative step to install the already-built executable.

A personal installation uses the following command as the desktop account.
The desktop session needs $HOME/.local/bin on PATH for the launcher.

```text
make install PREFIX="$HOME/.local"
```

### Build and run on Ubuntu

The Linux CI job builds and tests on Ubuntu 24.04. The desktop account
can install these packages and the program with the following commands.

```text
sudo apt update
sudo apt install git build-essential pkgconf qt6-base-dev qt6-wayland libglib2.0-dev libhunspell-dev libarchive-dev poppler-utils hunspell-en-us mythes-en-us libxcb-cursor0
git clone https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
sudo make install
```

Open Crumb Writer from the desktop application menu. The same per-account
installation prefix works here. DESTDIR can stage an installation for
packaging. The Qt resource and the installed sizes (16 through 256 pixels)
use the official Crumbs website's favicon. The desktop file and the Wayland
application ID share the identifier org.thecrumbs.CrumbWriter.

### Update

On an existing FreeBSD source installation, add en-mythes for the offline
thesaurus. On Ubuntu add mythes-en-us. The source tree supplies the
MyThes lookup engine. New builders can use the package lists above. Save the manuscript and close
all Crumb Writer windows. In the existing checkout on main, update as the
desktop account.

```text
git pull --ff-only
```

Repeat the original make install command with the same account and prefix.
Launch from the desktop menu. Help > About Crumb Writer opens About and shows the installed
version. The command crumbwriter --version also prints "Crumb Writer 3.3".

### Opening a manuscript

Ctrl+O opens a manuscript. Opening places the caret at the end of its text,
just before a final newline when present, with the preceding writing visible.
The default on the next launch is to restore the open windows and tabs. A
first launch and Ctrl+Shift+N open an untitled document. Opening a file that
is already open raises its existing window at its current writing position.
An optional filename argument activates that manuscript after session restoration. Several filenames open tabs in the active window.

## Mode and manuscript structure

The right end of the status bar shows Crumb mode or Generic mode. The mode is
derived from the current first physical line. A literal // outside a URL
marks Crumb mode. Embedded slashes in a web address, such as the pair in
https://www.thecrumbs.org/, belong to the address. Any other first line,
including an empty line, selects Generic mode. Inserting, removing or undoing
the first-line delimiter changes the mode immediately. Saving in either mode
writes UTF-8 without a byte order mark (BOM). src/storage.c accepts a leading
BOM on input and omits it from saved text. A startup backup preserves the
original bytes. Fonts, wrapping and navigation aids are display choices. A
saved manuscript contains its text and physical line endings.

### Writing crumbs

In Crumb mode every physical line holds one piece. On line 1, the title of
the entire work is immediately followed by // and the first crumb. No spaces
are needed around //. Choose a distinct header label for each collection.
The example fits on one physical line.

```text
Cranolos - Manolo’s Crumbs//Cranolo 1: The Inspector: A goose audits the moon for bumps.
```

The header "Cranolo 1" combines the label, a space and a positive decimal
sequence number. The first colon ends the header. "The Inspector" is the
title of the piece. The second colon ends the title. All remaining text is
the body, including its punctuation, additional colons, verse separators,
URLs or inline-footnotes inside ‹{ }›. Either title or body may be empty.
An unfinished line stays editable. Crumb 1 occupies file line 1, and the
line number increases with each piece. A title such as "Night Audit #2"
carries a separate number for one recurring genre.

A fresh installation selects 14-point Georgia on Windows, Charter on macOS,
or Noto Serif on BSD and Linux, falling back to the available serif family. Headers are
italic, titles bold and bodies normal. The full editor width is available.
An ordinary resize, tiling, or moving the sidebar divider rewraps prose.
There is a gap of about a quarter of a text line between physical crumbs.
Wrapped rows within the same crumb keep normal line spacing. Scrolling and
jumps take effect immediately.

The official website offers a real example of publishing this format. Its
Reader loads Crumbs.txt and validates its Crumb headers against file line
numbers. For line 1, the parser extracts the title "The Game" and its body.
The page links directly to that individual piece and supports browsing,
search and favorites. The README gives a second worked example using the
Cranolo label above.

```text
Published manuscript   https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Crumbs.txt#L1
Reader parser          https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Reader/core.js
Read The Game          https://www.thecrumbs.org/Reader/?crumb=1
```

### Writing novels and other prose in Generic mode

Each prose paragraph occupies one physical line. A title starts with a Pretty Text prefix on that line. The writing view wraps long paragraphs to the window and shows titles in their selected size. Main Title and Titles 1 through 5 can appear anywhere. In the writing view, Enter normally inserts a blank line and moves to the following paragraph. An ordinary blank and the blank on either side of a title each have their own percentage in Settings → Generic mode. Converting a paragraph into a title inserts its enabled title-side blanks in one undoable edit. [Format reference](docs/Pretty-Text-Format.txt) · [Settings](src/qt/preferences.cpp)

Ctrl+Shift+4 searches Titles. Document order shows the hierarchy. Shift+F7 changes to alphabetical order. Choosing a title places its beginning at the top of the writing area. End of document stays last and moves to the end of the last real paragraph. Ctrl+Shift+3 searches the text of visited paragraphs and Ctrl+Shift+I opens the statistics for nonblank paragraphs. [Titles panel](src/qt/navigation.cpp) · [Navigation tests](tests/qt/test-navigation.cpp)

## Word counts, statistics and daily totals

For an individual crumb, count the header, title and body. On line 1, omit
the work title and its // delimiter. Count runs separated by whitespace.
An em dash separates adjacent words. A slash with one ordinary space on each
side counts as a separator. An attached hyphen or apostrophe stays part of
its word. A standalone punctuation token still counts, so "Crumb 2: :" has
three words. In the example above, "Cranolo 1: The Inspector: A goose audits
the moon for bumps." has 11 words. Its full physical line has 15 because the
work title contributes four (including the freestanding hyphen).

The official whole-file count includes the work title. Use this command
in the host locale on FreeBSD, Linux or macOS.

```text
sed -e '1s@//@ @' -e 's/—/ /g' -e 's@ / @ @g' Crumbs.txt | wc -w
```

The first substitution replaces the first // on physical line 1 with a
space. The remaining substitutions operate on all lines, converting each
em dash and each nonoverlapping literal " / " to spaces. wc -w counts the
result. For an individual first crumb, strip its actual work-title prefix
before applying only the last two substitutions. Generic mode applies the
whitespace, em dash and spaced slash rules directly to the prose and
counts URL slashes as part of their token.

After sed makes those replacements, FreeBSD and Apple wc -w classify
individual unsigned bytes with the native locale. Their wc decodes whole
multibyte characters when -m is supplied. GNU wc on Ubuntu reads whole
characters in a UTF-8 locale.

Windows reproduces FreeBSD 15's wc -w in C.UTF-8 without invoking a
shell. In this byte range the separator values are ASCII whitespace and
0xA0. For example, a narrow nonbreaking space (U+202F, bytes E2 80 AF)
between two letters leaves one word. A word joiner (U+2060, E2 81 A0)
between the same letters splits them into two words because of its last
byte. The Windows display language has no effect on these rules.

Ctrl+Shift+I opens modeless Manuscript Statistics. In Crumb mode, Crumbs
counts recognized records. Total words includes the first-line work title
and words on unfinished lines. In Generic mode, Paragraphs counts nonblank
physical prose lines, including recognized headings. Markers and blank lines supply no
words or paragraphs to the average. In either mode, the average divides the
whole-manuscript total by the indicated count and displays two decimal places.
An empty manuscript shows zero. Figures share a right-aligned column with
padding, locale-specific number separators and US English formatting for
the C locale. Four-digit totals always show grouping. Ctrl+C or Copy copies
all three figures with their labels.

In Crumb mode, New today counts the new recognized crumbs still present on
the local calendar date. Add three and delete one of them to leave two.
Undo restores the third. Deleting a crumb from an earlier day leaves the
count intact. In Generic mode, the compact top right panel shows only
"New words written today" and a grouped, signed net word count. It measures
the change from the day's starting word total. Deleting more words than
were added can give a negative result. Undo and redo affect it.

These counters persist per manuscript across sessions. Midnight begins a
new local day even if the editor stays open. The per-manuscript data live
under crumbwriter/daily in the account's Qt data directory. On FreeBSD
and Linux this is $XDG_DATA_HOME/crumbwriter/daily, which normally resolves
to ~/.local/share/crumbwriter/daily. On reopening a manuscript the editor
closes the saved count file before replacing it, so Windows can restore a
checkpoint or start a new day without a file-sharing error.
The daily state preserves the crumb identities and word-count baseline
needed to recover the appropriate totals, including after discarded edits.
A successful manuscript or recovery-draft save checkpoints the saved revision.

## Appearance and editing

The active crumb or paragraph uses a faint tint of the desktop accent on
all its wrapped lines in both light and dark themes. When the main
window loses focus, the whole manuscript takes a softer gray and the band
disappears. Dark paper keeps light text. Focus in a side panel, Find, or
Replace belongs to the main window. Selections, search matches, warnings,
spelling marks, and synonym hints use colors appropriate to the chosen
palette. Settings offers Follow desktop, Light, Dark, and a manuscript font
from 6 to 96 points.

F10 opens File in the menu bar. The toolbar carries Open, New, Save, Find,
Font, writing size and Style. Three-line buttons beside Characters and
Recurring open those lists' options. From a list search field, Shift+Tab
focuses its menu button. Space, Enter or Down opens the focused button.
Escape closes its menu.

Explicit Light or Dark applies to the complete application, including
popups, the About link, file and color pickers, and confirmations. On
Windows and macOS these choices use Qt's Fusion controls so the style
paints the background and foreground together. Follow desktop restores
the desktop style and system dialogs. FreeBSD and Linux keep their
desktop widget style. Opening another manuscript clears the previous
file's notice before displaying any warning about the newly opened file.
The close and confirmation buttons in an explicit theme use their text
labels. Confirmation dialogs display the full question and its choices.
Follow desktop honors the desktop's standard button and dialog icons.
The built-in Open and Save As dialogs use the active theme's ink for
Back, Forward, Parent Directory, New Folder, List View, and Details.
When both KDE Breeze icon sets are installed, an explicit appearance
uses its matching set for folder and file-type icons. A selected filename
keeps its highlight while its icon is drawn on the list's normal background.
Search fields in both sidebars, Bookmarks, and Insert Symbol show a clear
button when they contain text. Clearing a field keeps the keyboard there.
The manuscript font applies to the writing area. Context
menus, spelling suggestions and the name list keep the interface font,
including when the manuscript is set to 96 points.

In Crumb mode, Ctrl+N uses the last recognizable label and one greater
than the largest valid header number. With no earlier label it uses Crumb.
An empty title produces "Crumb 42: : " with the caret after the final space.
In a blank window, typing the work title and // switches to Crumb mode.
Ctrl+N then creates the first header on that same line. Change Crumb to a
particular label once and the next header reuses it. Existing terminal line
breaks follow the newly appended crumb. One Undo removes the new record and
restores the exact original selection, caret, and view. Redo returns to
the newly appended body or paragraph. The Genres action uses the same edit.

Typing "Haiku #" in a title completes the next number from the nearest
earlier Haiku. The typed genre spelling is preserved. With no previous
occurrence, the hash remains available for writing. A hash in a body is
literal. The Genres list shows the most recent number of each genre. The
button beside Genres, or Shift+F7, switches between alphabetical order and
increasing last number, with ties sorted by name. The choice is remembered.
Activating "Portrait #42" appends a new crumb titled "Portrait #43"
and focuses the body. Ctrl+Shift+4, a fragment of the genre name, and
Enter do the same from the keyboard. A title such as "Negation #10, Confession #3" indexes
both components. "Fingers (Haiku #157)" also contributes to Haiku.

Bold red digits flag a header whose number differs from its one-based
physical line, or a numbered genre that breaks its sequence. The first
occurrence of each genre expects 1. Subsequent occurrences use the previous
written ordinal plus one. In Haiku #1, #3, #4 the 3 is flagged and the 4
follows normally. Blank or unfinished physical lines count toward header
line numbers. F4 and Shift+F4 visit the next or previous warning, select
the digits and show the expected and actual values. Saving preserves the
written numbers.

Tabs and runs of ordinary spaces become a single ASCII space. Pasting
normalizes the whole insertion and its edges in one undoable edit. Newlines,
blank lines and nonbreaking spaces are preserved. A space typed at the end of
a crumb stays available for the next word, including across a live save.
Backspacing over the last word also leaves its preceding space available.
Leaving the crumb or beginning a search trims a pending trailing space. Saved
manuscripts, drafts and copied crumbs omit trailing ASCII spaces and tabs.

Smart punctuation operates on typed keys and committed input-method text.
A following character supplies context for straight quotation marks and
apostrophes. Typing the t in Don't produces Don’t. Typing a space after
Pepe," produces Pepe,” and the space. Typing the s in new--s produces new—s.
Three periods become … when the sequence is resolved. Moving the caret,
leaving the editor, an explicit save, or closing the document resolves
pending punctuation. A paste or search replacement keeps its literal
punctuation. Settings can disable smart punctuation. Curly punctuation
belongs to the saved UTF-8 text.

Ctrl+Z undoes a continuous run of typing, including spaces, pauses, smart
punctuation and completed input-method text. Consecutive Backspaces form
one step, and consecutive forward Deletes form another. Switching operation,
moving the caret, entering a line break, pasting, or explicitly saving ends
the typing run. An automatic save may publish part of a run while typing
continues. Undo still covers the complete run. Ctrl+Shift+Z replays the
same edits, including typographic characters and genre-number completion.

Settings → Writing → Copy deleted text to the clipboard defaults to off.
Read an existing editor/copy-deleted preference as stored. Cut always
writes to the clipboard. Plain Backspace or Delete with no selected text
never writes to it, even on autorepeat. Those edits still coalesce for
undo. With the option enabled, erasing an explicit selection, word, or
entire crumb copies the removed passage. Pasting over a selection reads
the incoming text before copying the displaced text. Replace All and
bulk spelling corrections copy the actual displaced passages in manuscript
order separated by LF. Automatic punctuation, normalization and replaying
undo or redo preserve the clipboard.

Visits are ordered most recent first. The list shows only titles in Crumb
mode (Untitled for an empty title), or the opening text of paragraphs in
Generic mode. Each visit carries its own caret position, so identical titles
can lead to different passages. Click an entry or press Ctrl+Shift+3, type
a fragment, and press Enter. Escape returns focus to the manuscript. F2
and Shift+F2 move back and forward among deliberate jumps. Alt+Left and
Alt+Right do the same. Refining a search keeps its original return position.
Ctrl+Shift+J and Ctrl+click first open any URL under the caret or pointer,
then look for a numbered crumb reference and finally for a previous mention
of a name or crumb genre. Both "crumb 200" and
"see Cranolo 200" work in a manuscript whose label is Cranolo. Numbered
references take precedence over names. A mouse jump searches from the clicked word,
and Back returns to the writer's caret before the click.

## Navigation and window keys

```text
Up / Down                Previous / next wrapped visual line
Home / End               Start / end of that visual line
Tab / Shift+Tab          Next / previous crumb field (title/body) or generic heading
Ctrl+Up / Ctrl+Down       Previous / next recognizable crumb or physical paragraph
Ctrl+Home / Ctrl+End      Start / end of the current crumb or paragraph
Ctrl+Page Up (RePág)      Start of the entire file, including any work title
Ctrl+Page Down (AvPág)    End of last crumb or paragraph, before final terminator
Ctrl+Shift+Up / Down      Extend selection to the previous / next crumb or paragraph
Ctrl+Shift+Home / End     Select to the start / end of the current crumb or paragraph
Ctrl+Shift+PgUp / PgDown  Select to file start / end of last crumb or paragraph
Ctrl+Space               Preview movement from the caret, then Enter to accept
Ctrl+Enter / Alt+Enter    Center the caret line / put its physical line at the top
Ctrl+N                   Append a crumb and focus its body, or start a new paragraph
Ctrl+1                   In Crumb mode, select the header and copy it in lowercase
Ctrl+Q                   Select and copy the current crumb or paragraph
Ctrl+Y                   Delete the current crumb or paragraph with manuscript focus
Ctrl+W                   Delete the selected text, word or space in the manuscript
Ctrl+Z / Ctrl+Shift+Z     Undo / redo
Ctrl+A / Ctrl+X           Select all / cut selection
Ctrl+C / Ctrl+V           Copy selection / paste
Escape                   Clear the selection and close Find when visible
F2 / Shift+F2             Back / forward after a deliberate jump
Alt+Left / Alt+Right      Back / forward through the same jump history
F4 / Shift+F4             Next / previous numbering warning
Ctrl+Shift+J / Ctrl+click Open link, follow numbered reference, or find previous mention
F5 (manuscript)           Accept a name suggestion or show completions
F6 / Shift+F6             Previous / next mention of the name or genre
Ctrl+2                   Select complete word at caret
F7                       Offline English thesaurus for selection or word
Ctrl+Shift+L, D/S/T       Web dictionary / dictionary synonyms / thesaurus
Ctrl+Shift+click          Next mention of the clicked name
Ctrl+U                    Insert Symbol
Ctrl+L                   Find header number in Crumb mode or line in Generic mode
Ctrl+Shift+3 / +4         Search Visit history / Genres or Titles
Shift+F7                 Change Genres or Titles sort order
F9 / Shift+F9            Show or hide navigation / synonym lists
Ctrl+Shift+F10           Arrange panels and columns for the current window
Ctrl+Shift+1 / +2         Search Characters / Recurring
F8 / Shift+F8            Review next / previous spelling issue
Ctrl+Shift+D             Open the manuscript dictionary
Ctrl+Shift+I             Open live manuscript statistics
Ctrl+B / Alt+B            Add a named bookmark / open Bookmarks
Ctrl+O / Ctrl+Shift+N     Open a manuscript / create an untitled window
Ctrl+S / Ctrl+Shift+S     Save / Save As
Alt+W                    Close the manuscript window from the manuscript
Ctrl+, / F10 / F1         Settings / File menu / keyboard reference
Help > About             About Crumb Writer
Alt+L (in About)          Show the full license offline
```

On macOS, Ctrl is the physical Control key and Alt is Option. The standard
Command shortcuts also work for New Window, Open, Save, Save As, Find, Select
All, Cut, Copy, Paste, Undo and Redo. Command+, opens Settings. Command+W
closes the current window. Command+Q quits through the usual save confirmation.
Control+Shift+Space starts movement selection when Control+Space switches
input sources. Control+Shift+B opens Bookmarks and Control+Shift+W toggles
Wrap in Find. Option combinations that produce writing characters can still
type them in the manuscript or search field.
On keyboards with media controls in the top row, hold Fn to use F1–F10.

During Shift navigation the starting point stays fixed. For example, keep
Ctrl+Shift held and press Down twice, then Up once. The moving end goes
forward two crumbs and back one. Ordinary Shift+arrows can continue, shrink
or reverse the selection from the same anchor. On the first crumb, Ctrl+Home
targets its header, while Ctrl+Page Up includes the work title. In Generic
mode, Tab visits the headings in file order and Ctrl+Up/Down move by physical
paragraph, including blank separators.

About is a separate modeless window. It shows the program version, programmer,
recipient, runtime Qt version, license and GitHub repository. Enter opens
the focused repository link in the desktop browser. Alt+L or the View License
button opens the embedded license in a separate window. The keyboard can
scroll and copy the text. Escape returns to About and Escape again closes it.

In Crumb mode, Ctrl+1 selects the original label and digits through the end of the header.
For "Crumb 42" the clipboard receives "crumb 42". Custom labels are also
lowercased. The colon and work title are outside the selection. Ctrl+Q selects
through the end of the crumb's body, excluding its terminating newline and
any first-line work title. Both operations copy plain text and leave the
copied span selected. Ctrl+Y deletes the crumb at the caret in one edit,
preserving the work title. It is a
manuscript shortcut. Typing in Find, Replace or the sidebar cannot invoke
that deletion through Ctrl+Y. In Generic mode Ctrl+Q copies the current
paragraph and Ctrl+Y deletes it. The newline is outside the copied text.
Ctrl+N starts a new paragraph at the end. Ctrl+1 has no header to copy.

Down or a click below the document can place the caret on a virtual row.
In Crumb mode the sidebar identifies its potential physical line. Navigation in this space
changes no manuscript bytes. Typing or pasting there materializes the needed
line breaks and text in one undoable edit. An existing final newline already
supplies an insertion point for the next paragraph. Escape returns to the
physical end. Ctrl+Enter centers the current wrapped line, including the
last one. Alt+Enter places
the current physical line's first wrapped row at the top while preserving its caret.

## Insert Symbol

Ctrl+U opens a modeless visual picker with Search focused. Search by an
ordinary description, Unicode name, theme, the glyph itself, or a hex code
such as U+2661. A search for "outline heart" finds ♡. Themes group
punctuation, typography, music, arrows, mathematics, and other symbols.
The 4.1.3 catalog includes 13,306 insertions across 32 themes, drawn from Unicode 18.0 and Emoji 18.0. Search for red dot or blue dot, a Latin character, or a full emoji sequence. The preview shows its glyph, name and code points. Space characters have a visible width guide.
The catalog is built into the executable.
The original themes and search terms accompany Unicode character names.
The [generator](data/update-symbols.py) reads the official Unicode data and emoji sequence files. Keep the four reserved guillemets absent from the picker, including recent and favorite entries. Ship the [Unicode license](data/unicode-LICENSE.txt) with the catalog.

Alt+S or Ctrl+F focuses Search, including from the open theme menu.
Alt+T or Ctrl+T opens the theme selector. Down enters the
grid. Use the arrows to browse, Enter or double-click to insert and close,
or Ctrl+Enter to insert and continue browsing. Ctrl+D toggles Favorite.
Escape closes. Favorites and the 32 most recently used symbols persist
across manuscripts on this computer. Each insertion goes through the
ordinary text-edit transaction and replaces any active selection.

## Window and panel layouts

Windows remember their dimensions and arrangement in local settings.
Ctrl+Shift+F10 opens Arrange Panels and Columns in a configurable window.
Choose a panel or table column, use Space to toggle its visibility, and
use the move and size controls to change its order and dimensions.
Characters and Recurring can be arranged independently, as can the current
information, visit history, and genres or titles. Previously saved layouts
fit the available space when a window opens on another display. KDE and
Krohnkite govern the outer placement and live size of tiled windows.
A tiled rectangle must never become a saved floating-window size for
the next manuscript. The second window can then take its own tile.

View → Restore Default Layouts restores the original arrangements for
the main and auxiliary windows. Layout preferences are per computer.
The manuscript's companion files and its contents are independent.

## Live movement selections

In the manuscript, press Ctrl+Space. The current caret becomes the fixed
origin. The bottom bar shows the typed command. Each keystroke, paste or
Backspace recomputes the selection from that same origin. Append the count
to the movement: j selects into the next physical line, j2 into the second,
and removing the 2 restores the first preview. Press Enter to accept and
leave the text selected. Escape restores the opening caret, selection and
scroll position. Incomplete input or a missing match displays the original
selection and keeps the command available for correction. Only an accepted
movement can register a visit.

```text
h / l           Left / right one character, including across physical lines
j / k           Next / previous physical line at the same character column
gj / gk         Next / previous wrapped screen row at the same horizontal position
w / b / e       Next word's start / a word's start backward / through its end
W / B / E       The same, using whole runs of non-whitespace as words
0 / ^ / $       Physical line start / first nonblank / physical line end
gg / G          First / last physical line, at its first nonblank
G42 or gg42     Physical manuscript line 42, at its first nonblank
fX / FX         Forward / backward through character X, including it
tX / TX         Forward / backward up to X, leaving it outside the selection
; / ,           Repeat the last accepted f/F/t/T in its original / opposite direction
qtext / Qtext   Forward / backward through the whole literal text, ignoring case
```

Character searches respect case and can cross paragraph or crumb boundaries.
Type t-2 to select up to the second hyphen to the right. In "red-fox
fled-quickly" with the caret before red, the result is "red-fox fled". An f,
F, t or T takes its first character as the target even when it is a digit.
For example, f23 finds the third 2. Counts following ordinary movements are positive.

In q/Q a phrase can contain digits or spaces. Use an asterisk to introduce
a repeat count. Type qt to preview the next t, add h for the next th, then
add `*2` for the second th. `Qth*2` finds the second preceding th. In either
direction the selection includes all of the matched phrase. Type `\*` for a
literal asterisk and `\\` for a literal backslash. `qfee\*2` searches for the
literal text `fee*2`. Ctrl+V can supply a phrase with actual line breaks.
Character and phrase searches stop at the corresponding manuscript boundary.
Enter finishes every movement, including a one-character command.

A four-row paragraph occupies one physical line. From its second screen
row, gj selects down to its third. From the same starting point, j selects
into the next paragraph. Movements use the nearest available column on a
shorter destination. Combining marks and emoji stay with their character
during horizontal movement.

## Search and replacement

Ctrl+F opens forward Find from the manuscript caret. Ctrl+G opens backward
Find from the same position. Ctrl+P starts a forward plain-text search and
Ctrl+R starts a forward regex search directly from the manuscript. In a
search field these keys switch the mode of the current search. Plain-text
input immediately selects the nearest
match in the opening direction and centers its starting visual line. Each
refinement starts at the original search caret. Clearing the query or
refining it to a missing match after a preview returns to the origin. Escape
closes the panel, clears the selection and returns focus to the manuscript.

Ctrl+H opens Find and Replace. Further Ctrl+H switches keyboard focus between
Find and Replace with, keeping both values. Ctrl+L opens direct number
navigation. Enter a positive number and press Enter. In Crumb mode the
number index finds matching headers and handles alternate labels, duplicate
numbers, direction and wrap. In Generic mode a number selects the physical
line, including a blank separator. Replacement is available in plain-text and regex modes.

```text
Ctrl+P / Ctrl+R / Ctrl+L   Plain text / regular expression / header or line number
Ctrl+M / Ctrl+W / Alt+W    Toggle match case / whole words / wrap
Alt+Down                  Show recent searches and focus the list
Enter / Shift+Enter       From query, repeat forward or back relative
                          to the opening direction
F3 / Shift+F3             Repeat in the opening / opposite direction
```

F3 and Shift+F3 also work with the panel closed. After Ctrl+G, F3 goes
backward. After opening forward Find or Replace, F3 goes forward. While the
Find controls have focus, Ctrl+W toggles whole words and Alt+W toggles wrap.
With the manuscript focused, Ctrl+W deletes and Alt+W closes the window.
Ctrl+N appends a crumb or starts a paragraph even from the Find field.
Escape closes the search bar from the search controls or the manuscript.
Completed queries retain their mode and options in recent searches. Arrows
and Enter recall a search. Repeating an identical query and options moves
that entry to the top. The Qt version reads existing 1.4 search history.

Text and regex start case-insensitive, with wrapping at file ends. Regular
expressions use GLib's PCRE syntax with multiline anchors and ungreedy
repetition. A dot matches a single character except a newline by default.
The following expressions can be typed directly in the Find field.

```text
Haiku #[0-9]+:         A numbered Haiku title through its colon
“.*”                   A single curly-quoted passage on one line
(?-U)“.*”              Through the last closing quote on that line
‹\{.*\}›               An inline-footnote with its literal braces
^Crumb ([0-9]+):       Capture a number in a header at the start of a line
```

In Crumb mode the work-title prefix precedes the header on line 1. In regex
replacement text, `\1` inserts the first capture. Plain-text replacement
treats its replacement literally. All… displays the number of replacements,
the number of affected lines, and up to four before-and-after examples.
Apply all executes the preview as a single undoable edit. Changes to the
manuscript, query or replacement invalidate the preview.

```text
PCRE2 syntax       https://www.pcre.org/current/doc/html/pcre2syntax.html
PCRE2 patterns     https://www.pcre.org/current/doc/html/pcre2pattern.html
Replacement text   https://docs.gtk.org/glib/method.MatchInfo.expand_references.html
```

## Characters and Recurring

The left panel has two alphabetical lists. Ctrl+Shift+1 focuses Search
Characters and Ctrl+Shift+2 focuses Search Recurring. Typing part of any
alias highlights the first case-insensitive match. All rows stay visible.
Up/Down cycle through the matches, wrapping at the ends. From the field or
list, Enter finds every occurrence of all aliases in the selected group.
Ctrl+Enter, a single left-click on the entry, and Insert at caret in either
sidebar menu share the same insertion command. A group with one name inserts
it immediately. A group with several names offers every saved form in order.
Choose with a click or with the arrows and Enter. Escape dismisses the
choice and restores focus to the manuscript with the original selection.
Finding or inserting clears the sidebar search field.
Insert opens Add with the selected manuscript text suggested as one alias.
On macOS, physical Control+I does the same in either the Characters or
Recurring search field or list. On a compact Mac keyboard, Backspace (often
labeled Delete) removes the selection in a focused synonym, bookmark, or
manuscript dictionary list. In a search or edit field it edits the text.
The field selects the suggestion so typing can replace it. Commas and quotes
are escaped using the companion-file syntax. Physical line breaks become
spaces and surrounding whitespace is trimmed. An empty selection opens a
blank field. Enter saves and Escape cancels. F2 edits the selected group
and Delete confirms removal. Open a search result to select its text in
the manuscript. F2 in the manuscript returns to the place where that jump
began. Shift+F9 shows or hides the entire left panel.

The right panel follows the same search rules. Ctrl+Shift+3 searches visit
history. Ctrl+Shift+4 searches Genres or Titles. Enter activates the current result. A visit or title jumps to its passage;
a genre appends its next crumb. In Genres Ctrl+Enter finds all occurrences.

A manuscript named Crumbs.txt has two UTF-8 text companions named
Crumbs.txt.characters and Crumbs.txt.recurring. Each physical line is one
group. The first synonym determines the display order and appears first in the
insertion menu.
The optional leading metadata fields ,no-complete, exclude this group from
automatic and F5 completion. The group editor exposes this as Exclude from
autocomplete (Alt+E), initially unchecked. Legacy rows retain their behavior.
Underlining, occurrences, spell exemptions and explicit insertion continue.
Separate aliases with commas. Spaces around separators are ignored. Put an
alias containing a comma in double quotes. Double a literal straight quote
inside a quoted alias. For example, this line has three aliases.

```text
"Fox, Captain", Red Fox, Captain Fox
```

Matching is case-insensitive and literal. A search for Fox finds the name
as a word. F5 reloads changes made to the list file in another editor.
Save As copies the lists alongside the new manuscript.

In Settings → Terms each list offers Automatic, On demand, or Off for
completion. The default minimum is three typed characters for an automatic
suggestion. A unique match shows a faint ending. F5 accepts that ending
as one undoable edit. If the ending would cover existing text or run off
the page, the status bar shows it instead. F5 works from one typed character
for on-demand lookup. F5 also opens a keyboard chooser when several names
match. Arrows and Enter choose, Escape dismisses. Ordinary typing uses
the alias the writer started, including multiword names.

Each list offers All mentions, Current group only, or Off for its thin
straight underline. A blank underline color follows the desktop or selected
theme. Recognition uses complete names with Unicode word boundaries and
treats straight and curly apostrophes as equivalent. A shorter alias
contained in a longer mention contributes no extra hit. In "Inspector
Goose saluted a goose", Inspector Goose and the second goose are two hits.

The matcher also indexes the current Crumb manuscript's genre names as
navigation terms. It drops them when the mode or source changes. Genres
use Recurring's underline preference and never supply a completion by
themselves. Longer overlapping matches suppress shorter matches; the
exact visible match in each occurrence excerpt is bold. Replace All uses
the matched source spans for its before previews.

F6 finds an earlier mention of any alias in the group under or immediately
before the caret. Shift+F6 looks forward. Ctrl+Shift+click follows a name
forward. macOS accepts Command+click and Command+Shift+click as well.
An alias belonging to several groups offers a keyboard chooser. A successful
jump centers its destination and records the departure in Back/Forward.
Reaching the first or last mention shows a brief message and leaves the
writer in place. Completion and underlining settings are independent of
navigation and of F3 manuscript search.

## Word tools, web addresses and status

Ctrl+2 selects a word including internal hyphens and apostrophes without
copying it. F7 opens the modeless Offline English Thesaurus against the
selected phrase or the word under the caret. The list groups alternatives
by sense. Arrows choose, Ctrl+C copies, Enter replaces the bookmarked
source span in one undoable edit, Ctrl+L focuses the lookup, and Escape
closes. WordTools closes its dialog on a manuscript change to protect the
captured range. The three Merriam-Webster commands share a two-key prefix:
Ctrl+Shift+L then D (dictionary), S (dictionary entry #synonyms), or T
(thesaurus). Escape cancels. Each sends only the selected term as an
encoded path component to the default browser. Local F7 stays offline.

http://, https:// and www. addresses are recognized across both modes.
Keep balanced parentheses/brackets; trim unrelated sentence punctuation.
The actual hit range has priority over local references and names. Open
with Ctrl+click, Command+click on macOS, Ctrl+Shift+J, or the editor's
Open Link context command. Spell checking skips the complete range in
underlines, review and bulk correction. Treat a singular possessive 's
or ’s as a suffix when checking a saved stem (Hedberg covers Hedberg’s).
Keep intact contractions and internal apostrophes such as I’m and O’Brien.

The center of the footer opens https://www.thecrumbs.org/ in the default
browser. Its text uses the ordinary foreground in both palettes. The left
writing status and right mode take priority at narrow widths or during
a movement or lookup command. Change footer layout only when the link
actually needs to appear or disappear. Help > Open TheCrumbs.org also activates it.
Tools > Set Today’s Count opens a modeless signed-integer editor. Reset to
Zero fills the field; Enter applies the chosen value. Generic words can
be negative. Crumb totals have zero as their lower bound. Keep adjustments
separate by local date, manuscript and mode and apply later edit deltas.
Persist explicit corrections to the current committed or recovery state
even when text is untouched; an older autosave must not roll one back.

## American English spelling

Spelling uses Hunspell with en_US and is enabled by default. In Generic
mode, the checker also reviews prose that resembles a numbered crumb header.
Ctrl+, opens Settings, where Check American English spelling switches it on
or off.
Underlined words can be reviewed from the keyboard with F8 and Shift+F8.
The correction dialog offers suggestions, an editable replacement, Replace,
Replace All, Ignore Once, Ignore All and Add to Dictionary. The manuscript
context menu also provides corrections. In the replacement field, Enter
applies the correction. Alt+A replaces all, Alt+I ignores once, Alt+L
ignores all, and Alt+D adds the word to the manuscript dictionary.
Ctrl+Shift+D opens that dictionary. Type to filter or press Enter to add
the typed word. Delete removes the selected entry and F5 reloads from disk.

Straight and curly apostrophes are equivalent for spelling, including in
contractions such as don't and don’t. Both synonym lists exempt complete
aliases. Listing Zorbo Marmalade exempts that full name. Adding Zorbo as
another alias or as a dictionary word accepts it on its own. The personal
dictionary for Crumbs.txt is Crumbs.txt.dictionary, a UTF-8 file with one
entry per line. Entries match regardless of case. Save As carries this file
alongside the copied manuscript.

## Named bookmarks

Ctrl+B bookmarks the current physical line. Each bookmark has a category and
a name. The default category on first use is General. The next add remembers
the previous category, so Ctrl+B followed by Enter adds its next numbered
bookmark. A category starts numbering at 1. A manually assigned positive
decimal name such as 7 can advance its counter. Deleting a numbered bookmark
preserves the category's counter. Names are unique inside a category.
The wider Add Bookmark dialog gives the category field room to show long
names and can shrink when the desktop tiles the window.

Alt+B opens a separate modeless Bookmarks window for that manuscript. Tree
view presents categories and names. A category with one bookmark opens that
line directly. List view displays category, name, physical line and the
current crumb title or paragraph opening. Filter matches category, name,
line and displayed text, ignoring case. Separate words can match different
columns. Enter opens the selected bookmark and returns to the editor.

Bookmarks follow text through editing. If a line is inserted above a
bookmark for line 200, it moves to line 201. Delete the target itself and
the next surviving physical line inherits the bookmark. If there is no
next line, the last surviving line inherits it. In an empty document the
destination is line 1. Undo reinstates the old target. Redo follows the
edit again. The final newline's insertion position is outside the set of
bookmarkable lines when a preceding physical line exists.

Inside Bookmarks, Ctrl+F focuses Filter. The arrow keys reach the results.
F2 on a result edits its name or category, Delete asks before removing the
selection, and F5 reloads the companion file. In the manuscript window, F2
continues to mean Back.

A manuscript named Crumbs.txt uses Crumbs.txt.bookmarks in the same
directory. The companion is indented UTF-8 JSON. Version 2 retains
lastCategory, the persistent counters and the bookmarks array. Each entry
contains category, name and the one-based line. Its context object stores
a target fingerprint and, when those lines exist, before and after
fingerprints. These are SHA-256 hashes of the exact lines in UTF-8.
The display label is read from the current manuscript. It changes with the
passage and is independent of the bookmark name.

Version-1 files open automatically. A bookmark initially uses its saved
line number, clamped to the available physical lines. Opening upgrades the
companion with the new format and context. When an outside editor changes
the manuscript while it is closed, the next open looks for the recorded target. Neighboring lines
help choose between identical candidates. The closest match to the saved
position wins a tie, then the earliest in file order. If the target is gone,
the neighbors identify its replacement or successor where possible.
If all traces have gone, the saved line is clamped to the current file.

Bookmark edits to a named file use a lock, compare the disk bytes and publish
atomically. A manuscript save captures the bookmark positions for that exact
revision. If typing moves a bookmark during the write, its newer position
is kept for the next save. An untitled manuscript keeps pending bookmarks in
memory. Save As carries bookmarks beside the new manuscript. A conflicting destination
companion triggers a notice and leaves the copy pending for recovery or
retry. Reload rereads changes made to the companion by another editor.

## Saving, closing and recovery

By default an existing manuscript receives a private backup in its own
directory before editing. The backup preserves the original bytes, including
a BOM, mixed line endings and original whitespace. Each opening gets a
unique filename, for example Crumbs.txt.YYYYMMDD-HHMMSS-xxxxxxxx.bak.

Manuscripts and drafts are written as UTF-8 without a BOM. Invalid UTF-8
and embedded NUL bytes are reported at open. File loading accepts LF, CRLF
or CR and exposes LF to the editor. A saved nonempty manuscript ends with one logical line terminator using the
existing line-ending convention. Remove trailing blank/whitespace-only rows
in both modes. An empty manuscript writes zero bytes. On opening an existing file, discard
surplus trailing empty rows before positioning the caret. The startup backup
still contains the original bytes. A bookmarked marker retains its physical
line when its hyphen count expands and its neighboring context agrees. The
daily header identity checkpoint ignores terminal empty rows. Older shapes
can be compared against the original opened layout so duplicate crumb header
numbers retain their distinct identities. Canonicalization of
the saved snapshot preserves an active editing position and open undo run. The storage layer preserves mixed endings
when matching existing lines. It also keeps adjacent CR and LF separators
distinct when an intervening whitespace-only line is cleaned. Ctrl+S can
strip an input signature and normalize spacing even on an untouched document.

Live saving defaults to one second from the first outstanding edit. Settings
can choose a delay from 1 to 30 seconds or manual saving. The GUI captures the
current text once per write. A worker per document performs UTF-8 encoding,
spacing cleanup, external-change verification and disk I/O. The editor can
accept new typing during this work. Each completed write acknowledges only
the revision that was actually saved. Later edits remain pending.

Before replacing a file, the writer checks its identity and exact disk bytes,
writes and synchronizes a temporary sibling, then publishes the replacement.
New destinations use exclusive creation. Existing local symlink targets are
resolved on open. A failing or externally changed manuscript displays a
notice and keeps the working copy. Ctrl+S retries, and Ctrl+Shift+S saves it
under a new name. A failing manuscript write attempts a private recovery
draft. With live saving enabled, untitled documents also receive drafts in
the account's GLib data directory under crumbwriter/drafts. On FreeBSD and
Linux this is $XDG_DATA_HOME/crumbwriter/drafts or ~/.local/share/crumbwriter/drafts.
Recovery drafts reopen as unsaved manuscripts at the next launch.

FreeBSD can finish updating an inode's change time after a successful
rename. If only that time changes during a save, the editor verifies the
file's exact bytes on the open descriptor, then checks the pathname again
before publishing. A replacement inode, edited bytes, or changed write
permissions still stop the save. This applies to the next save after Save As
over an existing file as well as subsequent live saves.

On Windows, native wide-character paths preserve names in every script.
The disk layer verifies the original file identity and bytes again under
a file lock, flushes the temporary file and replaces the target using
Windows file APIs. Backup creation never overwrites an earlier backup.

Closing with queued edits, an active write, a save failure or pending companion files
opens the Unsaved Changes dialog. A fully saved document closes directly.

```text
Save and Close          Save the latest edits, then close on success.
                        An untitled manuscript opens Save As.
Discard Unsaved Changes Drop pending edits and remove the recovery draft.
                        Previously committed edits remain on disk.
Keep Editing            Return to the manuscript. Escape chooses this.
```

The close confirmation pauses automatic saves. Discard can cancel a write
before the atomic publish point. A prior live save, or an in-flight write
already past that point, is already on disk. The startup backup retains the
pre-session bytes. A failed Save and Close keeps the window available.

## Implementation and maintenance

The default make target builds the Qt application. Each physical manuscript
line maps to one QTextBlock. Qt cursor offsets use UTF-16 code units, disk
operations use UTF-8 bytes and the C parser counts Unicode code points.
Convert at the model boundary. The plain-text snapshot preserves nonbreaking
spaces and converts document paragraph boundaries to LF. Only the disk layer
reintroduces physical line endings. Formatting and search highlights stay
outside the manuscript text.

The manuscripttext adapter preserves literal U+2029, U+FDD0 and U+FDD1,
which Qt uses internally for document structure. Reading spans through this
adapter keeps file bytes, clipboard text and search positions consistent.

The [repository file map](#repository-file-map) identifies every source, workflow, package definition and test. Paired headers and implementations appear together there.

The first spelling request loads the US dictionary on a background thread.
The Windows and macOS installers supply SCOWL's US English dictionary in
dictionaries/en_US.aff and en_US.dic, next to the executable on Windows and
under Contents/Resources on macOS. These bundled files take precedence over
other dictionaries. FreeBSD and Linux installations use the operating system’s
dictionary packages. The OpenBSD port stages its pinned word data under share/crumbwriter.
The build passes -pthread to the C++ compiler and linker so FreeBSD can
start that thread. All editor windows share the loaded dictionary.

Each manuscript has one QPlainTextEdit with a QSyntaxHighlighter. It follows
the widget width. A Qt plain-text layout computes visible paragraphs at the
current width. The background band is painted over visible wrapped rows. In Generic mode
confirmed heading-marker blocks have zero layout lines in normal view.
Visible paragraphs retain their own line heights and intentional blank lines.
Whole-file regex scans and replacement planning can run in the background.
Stale results are invalidated when the query or document changes.

Characters and Recurring feed a shared case-folded prefix tree. Matching
caches offsets within individual text blocks. Editing a paragraph invalidates
that paragraph. Moving or wrapping a block at a new width can reuse its
relative matches. The Occurrences window processes blocks in short batches
and uses the same matches as underlining and navigation.

Every typed or deleted character completes its own QTextCursor edit block
so model observers, painting and autosave can see the new text immediately.
The next uninterrupted operation of the same kind uses joinPreviousEditBlock
to group native undo commands. Smart punctuation and genre completion occur
inside the same transaction. Autosave reads a snapshot independently.

Shift navigation calculates the same destinations as ordinary Ctrl navigation
and retains QTextCursor's anchor. Vi commands start at the active caret and
recompute each candidate from the same opening position. Enter accepts the
result. Escape restores the prior selection and scroll position. Physical
line motion counts graphemes. Wrapped-row motion uses the current QTextLayout
and horizontal pixel position. Literal character and phrase finds scan only
the blocks they visit. A query containing an actual newline uses the full
manuscript snapshot. An incomplete command never edits the document.

On the Linux/X11 test machine, Xfwm tiled the complete editor from
1050 x 680 to 672 x 990 with the last of 3,371 crumbs on screen. In two
unedited trials, version 2.0 drew the resized manuscript in 18.48 ms and
14.69 ms. The process used 0.02 and 0.03 CPU seconds across the respective
observation windows of 2.15 seconds. In version 1.4 the same window resize
used 1.83-1.90 CPU seconds. Ten characters typed during a separate tile reached
the last crumb on disk through normal live saving. These are Linux software
paint measurements. The resize test also runs natively on FreeBSD and
prints its own results for 3,371 and 25,092 synthetic crumbs.

The model uses each edited range from QTextDocument. A same-line change
reparses that line, and a genre edit revisits affected successor warnings.
A change to physical line numbering reuses the parsed records for unaffected
text. Header lookups use duplicate-aware sorted positions, and genre
completion finds the nearest earlier occurrence. In Generic mode the next confirmed ASCII marker sets the heading level.
A level-one heading on file line one receives the Main Title name and size. An ordinary edit can
change the role of an adjacent paragraph. Changing the first-line mode
reclassifies the manuscript and updates the outline, statistics, status bar,
search labels, and editor formatting. Each manuscript session owns its mode.

Visit and jump history follow live cursor positions. BookmarkAnchors adds
undo destinations and a persistent line reference to each named bookmark.
Opening an unchanged manuscript reads just the bookmark neighborhoods. A
displaced target triggers a shared index of line fingerprints for relocation.

On FreeBSD and Linux, settings live in $XDG_CONFIG_HOME/crumbwriter/settings.ini
or ~/.config/crumbwriter/settings.ini. On Windows and macOS, the editor
stores its INI file in Qt's per-account settings location. The last document
is a local file URI. Local single-instance forwarding uses a user-scoped
connection and a lifetime lock. The system window manager controls geometry
and decorations. The attached F1 reference, Settings and bookmark windows
can stay modeless while the manuscript is open.

## Building and publishing the installers

The Windows and Mac jobs use CMake, Ninja, pkg-config, Qt 6 Widgets and
Network and XML, GLib/GIO, libarchive, Hunspell and a C11/C++17 toolchain. The CMake project
reads its version from src/qt/buildinfo.h, the same source used by About.
From an MSYS2 UCRT64 shell on Windows or a native Mac development shell
with the matching dependencies, use these commands in the repository.

```text
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The resulting development executable uses the local dependency installation.
For a distributable copy, the platform workflows stage the runtime,
plugins, dictionary, licenses and corresponding sources. Windows uses
Inno Setup. On macOS the build produces native Apple silicon and Intel
copies, combines their executable code into one universal app, signs the
finished bundle locally and places it in a disk image.

Native runner labels, dependency installation and packaging commands
live in .github/workflows/windows.yml and .github/workflows/macos.yml.
The installed-program test runs the packaged executable with --smoke-test.
It opens a real editor window, decodes the icon, reads the embedded license,
checks US spelling, a curly-apostrophe contraction and a real thesaurus lookup, and round-trips a
Unicode-named manuscript with its backup and personal dictionary. The
Windows and Mac checks require the dictionaries shipped inside that package.
FreeBSD package checks exercise clean installation, upgrades, launch, removal and preservation of personal files. The full release workflow builds one Linux Flatpak against the KDE 6.11 SDK. Its test installs the bundle in a fresh account, launches the GUI and opens a second file through desktop activation. It exercises upgrade, removal, content retention and the bundled dictionaries. The Linux native check also builds and runs the editor independently of packaging. The FreeBSD 15-only development target builds only its named test package. [Checks workflow](.github/workflows/check.yml) · [Flatpak build](packaging/flatpak/build.sh) · [Flatpak installation test](packaging/flatpak/test-install.sh)

A full development check generates temporary OpenBSD port metadata for the exact development source. The tracked port stays bound to the published distfile throughout development. To prepare a release, stage the source changes, run `python3 packaging/openbsd/dist.py /tmp/crumbwriter-port-source --update-distinfo`, and commit the updated port Makefile and distinfo together before publication. The release workflow passes `release=true` to the shared checks so they validate the committed release metadata. [Port tool](packaging/openbsd/dist.py) · [OpenBSD workflow](.github/workflows/openbsd.yml) · [Publication](.github/workflows/release.yml)

The release source must belong to the working branch or the default branch. The version
comes from buildinfo.h. A versioned release branch or tag selects the commit,
as does a manual run on the working branch or the default branch. An existing tag
must point to that same commit. For a development release, publish and verify
the immutable downloads first, then update the README on the working branch and
fast-forward main to the documentation commit.

Platform checks for different candidates can run concurrently. Publication is serialized, and the publisher verifies the branch still points to the tested commit before drafting and again before making the release public. All required platform jobs must pass before publication. The publishing job
collects their tested installers and matching source archives, computes
SHA256SUMS, and obtains GitHub build attestations for the release packages and the
checksum list. It uploads everything to a draft, checks the uploaded file
digests, and publishes the release. It then verifies GitHub’s immutable
release record and all downloadable packages with gh release verify and
gh release verify-asset. A correction to a published build uses a new version.
The installed editor and ordinary downloads do not require GitHub CLI.

This repository has enabled immutable releases. The repository control is
under GitHub Settings > General > Releases > Enable release immutability.
For a new fork, enabling it before publication protects subsequent releases.
GitHub locks each published release's tag to its source commit and prevents
changes to the attached files. The workflow independently refuses to replace
an existing public release. GitHub's signed build record verifies which
repository and workflow produced a downloaded file, including a copy
acquired elsewhere.

```text
https://docs.github.com/en/code-security/how-tos/secure-your-supply-chain/establish-provenance-and-integrity/prevent-release-changes
```

## Verification

Use make check-core for the parser and storage tests without a display. In a
graphical session, make check runs the core and Qt suites. make check-gui
runs the model, document store, bookmarks, synonym lists, spelling,
navigation, editor, live movement selections, search, window, appearance,
layout, symbol picker, interactive synonyms and resize
tests. The resize test measures a completed paint after typing in a moving
window with recognized aliases on every paragraph and checks the actual text
and caret. The editor, search and Vi tests exercise movement, clipboard and
replacement across folded headings, including undo and terminal headings.
Window tests cover keyboard and mouse synonym choices, cancellation, both
sidebar menus, toolbar spacing and the File menu's blank tab. The native
Wayland test selects from a heading into the next visible paragraph and
checks the saved UTF-8 bytes after replacing the selection. The KDE Plasma
keyboard test confirms both the primary name and an alternative in tiled windows.
It also drives both command prefixes from a real desktop keyboard. Window
tests deliver ordinary keypresses and input-method preedits and commits, and
capture the requested lookup URL locally. Model and editor tests check the
first-line title moving between positions, ordinary blank rows and legacy files.
The installed-package smoke test verifies the embedded symbol
catalog by searching for U+2661.
The layout suite opens two manuscripts under simulated tiling and reopens
a saved floating window after its monitor disappears. It checks that the
width fits the available display and the saved height is recovered.
The same Makefile supports FreeBSD base make and GNU make.

### Visual checks for controls and windows

Whenever a control or window is added or changed, open it by its usual
keyboard route in both Light and Dark. Inspect its parent window, menus,
and any dialog it opens. Check empty prompts and typed text, selections,
focus, enabled and disabled actions, icons, and the fit of labels at a
narrow window width. Switch back to Follow desktop and check the native
appearance. Include the affected view in the native appearance audit so
the change can be exercised again.

The audit drives the editor with a disposable manuscript. On FreeBSD and
Linux, build it with make tests/qt/test-gui-audit. In an X11 desktop,
these commands capture either just Settings or the full application:

```text
./tests/qt/test-gui-audit --platform-name xcb --output /tmp/cw-settings --view 'settings-*'
./tests/qt/test-gui-audit --platform-name xcb --output /tmp/cw-appearance
```

The CMake target is also called test-gui-audit. Use its executable with
--platform-name windows on Windows and --platform-name cocoa on macOS.
Each theme gets its own PNG images and report.json. The report records
the Qt version, platform, measured contrast, and failed checks. Review
the rendered images as well as the numbers. A readable menu can still
show the wrong symbol, and an offscreen test can miss native painting.

For a new or changed control or window, repeat the focused check on
Windows, macOS, FreeBSD, and Linux. For changes to shared icons,
styles, or palettes, run the full audit on all four. Inspect the main
window, both manuscript modes, the search and panel menus, and every
auxiliary window. The native CI jobs preserve the pictures and reports
as gui-audit artifacts, including available evidence from a failed run.
Correct each defect, repeat its focused check, and rerun the affected
platforms and themes. Before a cross-platform appearance release, review
the four-platform full run on the revision being shipped.

Check the six command icons in Open and Save As, including Forward after
visiting two directories and the selected List View and Details buttons.
File-type artwork comes from the desktop. Inspect ordinary and selected
file rows and verify the filename is readable in each.
Check thin file-type artwork at 100%, 150%, and 200% display scaling.

The full run also captures the main window, sidebar searches, Bookmarks,
and Insert Symbol after returning to Follow desktop. Use --theme desktop
--view main for the main window alone. Compare the sidebar's placeholders
and selection with a stock input field on
the same desktop. A desktop may supply very faint placeholder text.
Check that enabled search prompts reach a contrast ratio of at least
4.5:1 against the painted field, including in the native Mac style.
Keyboard checks include opening the overflow menu in a narrow toolbar
and dismissing a manuscript notice.

The Windows job first exercises the x64 build on Windows Server. A
separate Windows 11 Arm desktop installs the same x64 setup program and
uses its Windows x64 emulation to run the installed editor and the
appearance audit with the packaged Qt libraries. Its gui-audit-windows-11
artifact includes the Windows edition, build, and host architecture.
The Mac jobs use Cocoa on both Apple silicon and Intel. Inspect the title
bar and Mac system menu screenshots alongside the application controls.
In Insert Symbol, check both ends of long arrows and both width markers
on invisible spacing characters. The grid measures the catalog samples
when it opens for the selected font and gives every item the full cell.

Check live movements with t-2 across crumbs, j then j2 followed by
Backspace, q and Q phrase previews with a count and a literal asterisk,
failed commands, input-method characters and physical versus wrapped rows.
Verify that Enter retains the selection, Escape restores its original
anchor and viewport, and intermediate previews stay out of visit history.
Editor and window tests check fixed Shift anchors, run boundaries, undo
across a completed live save,
quoted synonym suggestions, crumb-title history, grouped statistics and the
keyboard path from F10 to the repository link and the offline license in About.

The document-store test drives a Qt event loop during live saves. It checks
Save and Close both before the worker acknowledges an automatic write and
after the saved revision reaches the window. A timed-out check reports its
name, condition, manuscript and recovery paths, current save state and last
storage error.
The Qt suites run independently. The FreeBSD job also exercises the
tiled desktop when a component check fails and retains the failing status.

With both side panels visible, the 2.1 Linux X11 test using Qt 6.8.2
changed the manuscript width between 613 and 383 pixels while typing.
Four runs on the release commit used 20 resizes and keystrokes per
manuscript. The 95th-percentile times to completed paint were 3.8, 4.3,
4.6 and 19.6 ms for 3,371 crumbs, and 5.8, 6.0, 7.5 and 35.9 ms for
25,092 crumbs. The native Wayland check also backspaced through a final
word, waited for autosave, typed a replacement and verified the saved
separator and replacement text.

The spacing test measures from the last wrapped row of one crumb to the
first row of the next. It checks the active accent band and the paper in the gap at
the screen's device scale, including on fractional-scale displays.

The 2.0 release built on FreeBSD 15.1 with Qt 6.11.3. In the native
Plasma 6/Krohnkite test, the window widened from 640 to 1280 pixels while
typing into the last of 3,371 crumbs. Every character reached the saved
file. The same release passed the Linux X11 and Wayland checks.

```text
https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/44833558438
```

For a counting change, compare each valid Qt model record against sed and
wc in the target locale. tests/qt/test-model /path/to/Crumbs.txt prints
one-based line numbers and counts for a supplied manuscript after its model
checks. Use tests/qt/test-model --stats /path/to/Crumbs.txt for whole-file
figures. The manuscript used to verify 2.1 contained 3,371 crumbs and
170,138 words, an average of 50.47. The official sed and wc pipeline also
returned 170,138. Exclude the work-title prefix when checking the first
individual crumb. Exercise supplementary-plane characters, combining marks, alternate
labels, repeated header numbers, compound genres and abbreviated drafts.

For 2.2, the desktop Statistics window showed 3,425 crumbs, 172,723 words
and an average of 50.43 for the supplied manuscript. The independent sed
and wc command returned the same 172,723 words.

Verification for 2.3 compared all 3,425 individual crumb counts with the
native shell rule. All matched, and the whole-file total was 172,723.
The resize test also types into the last of 25,092 generic paragraphs.
The native Wayland check changes a manuscript to Generic mode, searches the
chapter outline from the keyboard, accepts j2 and writes over the selection.

For Generic mode, verify that an unmarked first line stays regular text even
when uppercase or followed by a blank. Mark it with = and compare its outline
rank and larger type with a later Title 1. Check periods and interior blanks.
Add and remove the first-line delimiter and edit either neighbor of a heading.
Try a first-line URL containing // and check that its file opens as Generic.
Check the daily net after deletion, Undo, a same-day reopen and a new local
date. Check that adding a marker makes a title, that interior blanks survive,
and that a nonempty file ends with just one terminator. Check the active/inactive
marker and the final Titles entry under both sorting choices.
Search every panel by keyboard without hiding rows. Exercise bookmark moves,
target deletion, undo/redo, v1 migration and reopening after outside edits.

Use disposable files for typing and storage tests. Check the bytes of
startup backups and UTF-8 output, all supported newline styles, an input
BOM, external edits, a failed write, a new edit arriving during a save and
each pending-close choice. Test bookmark companion writes independently,
including Save As and externally changed JSON.

Test the writing window under actual Plasma/Krohnkite tiling and native
Wayland input. Resize a window while typing in the last crumb of a large
manuscript. Verify the entered text and saved bytes, caret visibility and
centering, current-crumb band and immediate scrolling. A first text paint,
key-to-paint delay and CPU consumed after resizing measure different costs.
The desktop checks live in tests/check-krohnkite.py and tests/check-wayland.py.
The tiling check reads window geometry from X11 and samples the active and
inactive paper colors with tests/sample-x11-paper.c.

Update this manual in the same change as each modification to Crumb Writer.
Update README.md and the in-app shortcut reference when controls, platform
dependencies or build commands change.

## Focused maintenance checks for the 2.6 controls

When a control changes, reproduce its normal keyboard path with the
native GUI audit in light and dark on FreeBSD, Ubuntu, Windows and macOS.
Select the affected views for routine work. Include adjacent focus,
selection and menu states. For changes to shared colors, fonts, menus or
window layout, run the full set. Inspect the rendered views, repair the
underlying control and repeat. Keep the previous native GUI audit procedure
and the desktop-theme checks. The new views are offline-thesaurus and
today-count. Also cover generic-manuscript with markers, the group editor
with its exclusion checkbox, bold occurrence excerpts, and the footer at
full and narrow widths. A fresh package installation must find both English
dictionaries offline. Compare SHA256SUMS and the installer subjects in the
immutable release after the native package lifecycle tests pass.

## Repository file map

The [version 4 additions](#source-files-introduced-in-version-4) form part of this inventory.

Every link below identifies one tracked file. Paired headers and implementations share a row. When adding or moving files, compare these paths with the output of `git ls-files` from the repository root.

- [Project files](#project-files)
- [GitHub workflows](#github-workflows)
- [Artwork, desktop integration and data](#artwork-desktop-integration-and-data)
- [Platform packaging](#platform-packaging)
- [Release and shared packaging tools](#release-and-shared-packaging-tools)
- [C core and platform I/O](#c-core-and-platform-io)
- [Qt application, windows and layout](#qt-application-windows-and-layout)
- [Manuscript model, editing and formats](#manuscript-model-editing-and-formats)
- [Navigation, search and writing tools](#navigation-search-and-writing-tools)
- [Tests and desktop fixtures](#tests-and-desktop-fixtures)
- [Vendored MyThes engine](#vendored-mythes-engine)

### Project files

| File | Purpose |
| --- | --- |
| [AGENTS.md](AGENTS.md) | Directs every contributor acting as an agent to the maintenance document. |
| [BETTER_AGENTS.md](BETTER_AGENTS.md) | Maintains the project history, decisions, working rules, manuscript reference, verification procedures and file map. |
| [README.md](README.md) | Introduces writing in both modes, installation, file formats, controls and licenses. Its Markdown supplies the offline Help topics. |
| [LICENSE](LICENSE) | Contains the Unlicense for original project work. |
| [NOTICE.md](NOTICE.md) | Identifies third-party components, their licenses, and where to find their notices and source. |
| [Makefile](Makefile) | Builds, tests and installs the editor with FreeBSD make or GNU make, including the desktop files and manual. |
| [CMakeLists.txt](CMakeLists.txt) | Defines the C core, Qt editor, native storage backend, resources, position-independent Qt code on ELF, test targets and platform-specific installation layouts. |
| [.gitignore](.gitignore) | Excludes local objects, generated Qt resources, test executables, Python caches and build output. |

### GitHub workflows

| File | Purpose |
| --- | --- |
| [check.yml](.github/workflows/check.yml) | Coordinates FreeBSD, Linux and OpenBSD checks, package installation, Linux Wayland/X11 and tiled Plasma desktop tests. |
| [openbsd.yml](.github/workflows/openbsd.yml) | Builds the checksummed source archive and native OpenBSD 8.0 port, then installs, exercises and removes the package in a fresh VM. |
| [macos.yml](.github/workflows/macos.yml) | Builds and tests on Intel and Apple silicon, collects the native audit artifacts, makes a universal disk image and exercises installation. |
| [windows.yml](.github/workflows/windows.yml) | Builds the x64 editor and installer, captures native appearance, and exercises installation and upgrade on Windows. |
| [release.yml](.github/workflows/release.yml) | Checks the requested version and commit, waits for native builds, attests the installers and passes the verified artifacts to the publisher. |

### Artwork, desktop integration and data

| File | Purpose |
| --- | --- |
| [bsd-first.svg](data/bsd-first.svg) | Provides the BSD first badge shown in the README. |
| [bsd-first-about.png](data/bsd-first-about.png) | Provides the offline BSD first badge for the light About dialog. |
| [bsd-first-about-dark.png](data/bsd-first-about-dark.png) | Provides the badge variant for a dark About dialog. |
| [bsd-first-LICENSE](data/bsd-first-LICENSE) | Carries the CC0 dedication for the BSD first artwork. |
| [crumbwriter.qrc](data/crumbwriter.qrc) | Assigns Qt resource paths to the application icons, symbols, badges, licenses, component notices and README. |
| [16×16](data/icons/16x16/apps/org.thecrumbs.CrumbWriter.png), [24×24](data/icons/24x24/apps/org.thecrumbs.CrumbWriter.png), [32×32](data/icons/32x32/apps/org.thecrumbs.CrumbWriter.png), [48×48](data/icons/48x48/apps/org.thecrumbs.CrumbWriter.png), [64×64](data/icons/64x64/apps/org.thecrumbs.CrumbWriter.png), [128×128](data/icons/128x128/apps/org.thecrumbs.CrumbWriter.png), [256×256](data/icons/256x256/apps/org.thecrumbs.CrumbWriter.png) | Provides the application icon rasterized at each listed size for the desktop and Qt resources. The macOS icon builder uses this artwork too. |
| [org.thecrumbs.CrumbWriter.desktop](data/org.thecrumbs.CrumbWriter.desktop) | Defines the desktop launcher, application icon, executable and supported file type. |
| [symbols.tsv](data/symbols.tsv) | Supplies the offline Insert Symbol catalog, including glyphs, code points, names, search terms and themes. |
| [update-symbols.py](data/update-symbols.py) | Regenerates the Unicode symbols and emoji sequences from local Unicode 18.0 data, retaining the curated catalog. |
| [unicode-LICENSE.txt](data/unicode-LICENSE.txt) | Preserves the Unicode data license that ships with the symbol catalog. |

### Platform packaging

| File | Purpose |
| --- | --- |
| [Info.plist.in](packaging/macos/Info.plist.in) | Template for the app bundle identifier, version, executable, icon and document associations. |
| [Read-me.txt](packaging/macos/Read-me.txt) | Gives Finder installation, first-launch, verification, upgrade and removal instructions inside the disk image. |
| [build.sh](packaging/macos/build.sh) | Builds, deploys, signs and tests one native CPU build, then archives the bundle and matching dependency sources. |
| [bundle.py](packaging/macos/bundle.py) | Relocates linked libraries, combines Intel and Apple silicon binaries and notices, signs the app and verifies bundle contents. |
| [dmg.sh](packaging/macos/dmg.sh) | Assembles the two native builds into the drag-to-Applications disk image. |
| [icon.sh](packaging/macos/icon.sh) | Converts the shared application artwork into the Finder icon. |
| [test-dmg.sh](packaging/macos/test-dmg.sh) | Tests mounting, installing, opening, upgrading and removing the packaged app on a native Mac. |
| [test-window.swift](packaging/macos/test-window.swift) | Identifies the installed app’s visible window and frame, or requests a normal quit, for the disk-image tests. |
| [dist.py](packaging/openbsd/dist.py) | Builds a deterministic ports distfile from tracked sources and pinned word data and verifies or regenerates its checksum. |
| [Makefile](packaging/openbsd/port/Makefile) | Defines the native OpenBSD port, dependencies, CMake options and installation of bundled dictionaries and notices. |
| [distinfo](packaging/openbsd/port/distinfo) | Records the SHA-256 digest and byte size of the distfile expected by the port. |
| [DESCR](packaging/openbsd/port/pkg/DESCR) | Supplies the package’s description for the OpenBSD ports and package tools. |
| [PLIST](packaging/openbsd/port/pkg/PLIST) | Lists the files installed by the port and the desktop database and icon-cache updates. |
| [org.thecrumbs.CrumbWriter.json](packaging/flatpak/org.thecrumbs.CrumbWriter.json) | Pins modules, runtime, application ID and desktop permissions for the Linux Flatpak. |
| [org.thecrumbs.CrumbWriter.metainfo.xml.in](packaging/flatpak/org.thecrumbs.CrumbWriter.metainfo.xml.in) | Provides the installed app’s AppStream metadata, release version and date. |
| [build.sh](packaging/flatpak/build.sh) | Exports the x86_64 Linux bundle and its corresponding sources from the checked-out git revision. |
| [test-install.sh](packaging/flatpak/test-install.sh) | Installs, launches, upgrades and removes the Flatpak in an isolated account. |
| [build.py](packaging/unix/build.py) | Builds a FreeBSD pkg from the Unix installation tree with the manifest, notices and matching upgrade fixture. |
| [test-install.sh](packaging/unix/test-install.sh) | Tests FreeBSD pkg contents, clean install, launch, upgrade and removal while preserving the writer’s files. |
| [PDF-HELPER.txt](packaging/windows/PDF-HELPER.txt) | Documents the separate Poppler PDF reader, its build and the source and notices shipped with it. |
| [crumbwriter.ico](packaging/windows/crumbwriter.ico) | Supplies the Windows executable and installer icon. |
| [crumbwriter.manifest](packaging/windows/crumbwriter.manifest) | Declares the executable’s Windows compatibility and runtime settings. |
| [crumbwriter.rc.in](packaging/windows/crumbwriter.rc.in) | Templates the version, icon and application manifest into the Windows executable’s resources. |
| [deploy.py](packaging/windows/deploy.py) | Stages the Windows Qt plugins, runtime DLLs, PDF helper data and related deployment files. |
| [installer.ps1](packaging/windows/installer.ps1) | Reads the app version, invokes Inno Setup and supplies the installer license and upgrade fixture. |
| [setup.iss](packaging/windows/setup.iss) | Defines the installer’s files, wizard pages, shortcuts, file registration and uninstall behavior. |
| [test-install.ps1](packaging/windows/test-install.ps1) | Exercises the Windows setup, installed files, window activation, upgrade and uninstall while checking personal files. |

### Release and shared packaging tools

| File | Purpose |
| --- | --- |
| [assets.py](packaging/release/assets.py) | Reads the version from the application header and supplies installer filenames and expanded release notes. |
| [3.0.md](packaging/release/changes/3.0.md) | Records the 3.0 release changes to tabs, structured prose, backup comparison and package coverage. |
| [3.1.md](packaging/release/changes/3.1.md) | Records the 3.1 changes to menus, document conversion, restoration, offline help and the OpenBSD package. |
| [3.2.md](packaging/release/changes/3.2.md) | Records the 3.2 changes to folded heading markers, new tabs and choosing a name to insert. |
| [4.1.3.md](packaging/release/changes/4.1.3.md) | Summarizes 4.1.3 features and Linux Flatpak distribution. |
| [3.3.md](packaging/release/changes/3.3.md) | Records the 3.3 changes to explicit first-line titles and two-key commands. |
| [notes.md](packaging/release/notes.md) | Provides the shared release-page text with placeholders for versioned downloads and release-specific changes. |
| [prepare.py](packaging/release/prepare.py) | Collects the installers and matching source archives, splits oversized source downloads and writes the checksum list. |
| [publish.sh](packaging/release/publish.sh) | Publishes the tested assets from a draft, checks uploaded digests and verifies the immutable release and installer assets. |
| [brew_sources.py](packaging/shared/brew_sources.py) | Finds matching sources, recipes, patches and notices for the Homebrew libraries and Qt deployed on macOS. |
| [msys_sources.py](packaging/shared/msys_sources.py) | Identifies the MSYS2 packages supplying the deployed Windows binaries and collects their notices, source and build recipes. |
| [source_files.py](packaging/shared/source_files.py) | Downloads and hashes archives, extracts upstream notices and indexes source files for the native packagers. |
| [stage.py](packaging/shared/stage.py) | Stages the pinned American English spelling dictionary and coordinates thesaurus, source and third-party notice collection. |
| [thesaurus.py](packaging/shared/thesaurus.py) | Stages the pinned American English MyThes/WordNet data, index and redistribution notices. |

### C core and platform I/O

| File | Purpose |
| --- | --- |
| [crumb.h](src/crumb.h), [crumb.c](src/crumb.c) | Defines and implements UTF-8 crumb header parsing, field offsets, word counting and detection of candidate web links. |
| [spacing.h](src/spacing.h), [spacing.c](src/spacing.c) | Defines and implements normalization of ordinary horizontal spacing and physical line endings. |
| [draft.h](src/draft.h), [draft.c](src/draft.c) | Defines and implements writing, finding and removing a writer’s private UTF-8 recovery drafts. |
| [storage.h](src/storage.h), [storage.c](src/storage.c) | Defines and implements shared manuscript reads, newline preservation, conflict checks, write gates, Save As and backup handling. |
| [storage-platform.h](src/storage-platform.h) | Defines the native disk snapshot and the contract for path resolution, reading, backup and atomic replacement. |
| [storage-posix.c](src/storage-posix.c) | Implements file identity, backups and checked atomic replacement on POSIX systems. |
| [storage-windows.c](src/storage-windows.c) | Implements the same disk operations with Windows paths, handles and file identities. |
| [pdftext.cpp](src/windows/pdftext.cpp) | Runs the separate Poppler C++ helper that extracts UTF-8 text from a PDF supplied on standard input. |

### Qt application, windows and layout

| File | Purpose |
| --- | --- |
| [main.cpp](src/qt/main.cpp) | Starts Qt, handles command-line options and package diagnostics, and enters the application event loop. |
| [application.h](src/qt/application.h), [application.cpp](src/qt/application.cpp) | Handles single-instance activation, command-line documents, window creation, recovery and application-wide quit. |
| [mainwindow.h](src/qt/mainwindow.h), [mainwindow.cpp](src/qt/mainwindow.cpp) | Defines the main window, assembles active-session controls and manages shared focus, appearance, footer and status. |
| [windowcommands.cpp](src/qt/windowcommands.cpp) | Builds the menus, toolbar, shortcuts and navigation focus commands for the main window. |
| [formattingtoolbar.cpp](src/qt/formattingtoolbar.cpp) | Creates and synchronizes the writing font, size and line-style controls and applies a chosen style to the active document. |
| [manuscripttabs.cpp](src/qt/manuscripttabs.cpp) | Opens, selects, moves, closes and reopens sessions in tabs, including save confirmation and path reuse. |
| [workspacestate.cpp](src/qt/workspacestate.cpp) | Saves and restores tab order, active session, named or recovery paths, selections and scroll positions. |
| [manuscriptsession.h](src/qt/manuscriptsession.h), [manuscriptsession.cpp](src/qt/manuscriptsession.cpp) | Owns one manuscript’s editor, file store and tools. Coordinates loading, saving, jumping and status for that document. |
| [manuscripttools.cpp](src/qt/manuscripttools.cpp) | Connects a session’s writing panels, symbols, statistics and companion-file state to the window. |
| [manuscriptcommands.cpp](src/qt/manuscriptcommands.cpp) | Handles pending Style and Merriam-Webster command prefixes, their final key or input-method commit, cancellation and prompts. |
| [preferences.h](src/qt/preferences.h), [preferences.cpp](src/qt/preferences.cpp) | Reads and writes application settings, provides the Settings dialog, and builds the F1 keyboard reference. |
| [buildinfo.h](src/qt/buildinfo.h) | Supplies the version and repository URL used by the app and build tooling. |
| [aboutdialog.cpp](src/qt/aboutdialog.cpp) | Builds About with project credits, the repository link, the BSD first badge and its offline license. |
| [helpwindow.cpp](src/qt/helpwindow.cpp) | Builds the searchable offline Help and Licenses windows from the embedded README, licenses and installed notices. |
| [controltheme.h](src/qt/controltheme.h), [controltheme.cpp](src/qt/controltheme.cpp) | Applies native, light and dark control palettes and keeps theme and standard button icons in sync. |
| [editorcolors.h](src/qt/editorcolors.h) | Computes foreground, warning, title-spacing hint, selection and paper colors from the active palette. |
| [commandicons.h](src/qt/commandicons.h), [commandicons.cpp](src/qt/commandicons.cpp) | Draws scalable command icons and supplies keyboard-aware menu buttons, search clear buttons and file-dialog icons. |
| [promptlineedit.h](src/qt/promptlineedit.h), [promptlineedit.cpp](src/qt/promptlineedit.cpp) | Keeps search prompts readable as the widget and its ancestors change style, palette or focus. |
| [layoutcolumns.h](src/qt/layoutcolumns.h) | Applies saved column visibility to the columns available in the current mode and keeps at least one available column visible. |
| [layoutparts.h](src/qt/layoutparts.h), [layoutparts.cpp](src/qt/layoutparts.cpp) | Adapts panels and table columns to the layout editor’s ordering, sizing and visibility controls. |
| [layoutdialog.cpp](src/qt/layoutdialog.cpp) | Presents the controls for moving, resizing and showing or hiding the available layout parts. |
| [windowlayout.h](src/qt/windowlayout.h), [windowlayout.cpp](src/qt/windowlayout.cpp) | Tracks, persists and restores dialog and manuscript window geometry, panels, columns and their default layout. |
| [packagesmoke.h](src/qt/packagesmoke.h), [packagesmoke.cpp](src/qt/packagesmoke.cpp) | Drives an installed editor through resource, spelling, thesaurus and Unicode file/companion checks using disposable data. |

### Manuscript model, editing and formats

| File | Purpose |
| --- | --- |
| [crumbmodel.h](src/qt/crumbmodel.h), [crumbmodel.cpp](src/qt/crumbmodel.cpp) | Classifies lines and modes, indexes crumb headers and genres, tracks numbering warnings, heading roles and word totals. |
| [genericparagraph.h](src/qt/genericparagraph.h) | Recognizes heading-marker rows, checks where each level is allowed and counts visible graphemes for saved marker widths. |
| [manuscripteditor.h](src/qt/manuscripteditor.h), [manuscripteditor.cpp](src/qt/manuscripteditor.cpp) | Provides the writing widget, syntax highlighting, typography, folded marker blocks and caret operations. |
| [editorinput.cpp](src/qt/editorinput.cpp) | Handles key and input-method events, paste, clipboard, spacing, genre completion, word deletion and undo grouping in the editor. |
| [prettytable.h](src/qt/prettytable.h), [prettytable.cpp](src/qt/prettytable.cpp) | Parses, repairs, wraps and renders a grid, maps positions and validates row, column and width edits. |
| [editortable.cpp](src/qt/editortable.cpp) | Edits cells through the source mapping, navigates the grid and applies lists within a column. |
| [tableview.h](src/qt/tableview.h), [tableview.cpp](src/qt/tableview.cpp) | Shapes each cell at the writing font size, measures logical rows, resolves visual line navigation, and paints styled text, selections and borders. |
| [editortableview.cpp](src/qt/editortableview.cpp) | Connects logical screen rows to the manuscript cursor, viewport, scrollbars, current-row highlighting, hit tests and input methods. |
| [tablecommands.cpp](src/qt/tablecommands.cpp) | Provides the Table menu, insertion dialog, validation, resize, row and column operations and conversion to prose. |
| [formattables.h](src/qt/formattables.h), [formattables.cpp](src/qt/formattables.cpp) | Maps source grids to formatted document tables, supports Markdown fenced grids and supplies the shared export table representation. |
| [officetables.h](src/qt/officetables.h), [officetables.cpp](src/qt/officetables.cpp) | Reads and writes native Word and OpenDocument table rows, cell content, widths and border properties. |
| [editorviewport.cpp](src/qt/editorviewport.cpp) | Paints active and inactive paper and the transient title-spacing hint, positions the caret and handles scrolling, resizing and virtual space past the last line. |
| [committedpunctuation.h](src/qt/committedpunctuation.h), [committedpunctuation.cpp](src/qt/committedpunctuation.cpp) | Tracks newly committed characters and resolves smart punctuation, including elisions, in the current typing context. |
| [genericlist.h](src/qt/genericlist.h), [genericlist.cpp](src/qt/genericlist.cpp) | Recognizes and continues bullet, number, letter and Roman-numeral prefixes and reconciles an explicitly typed or pasted prefix. |
| [guillemetmarkup.h](src/qt/guillemetmarkup.h) | Pairs guillemets within a physical paragraph and derives the visible text for markup-aware presentation. |
| [guillemetediting.cpp](src/qt/guillemetediting.cpp) | Wraps and unwraps guillemet emphasis and handles the corresponding editing command. |
| [manuscripttext.h](src/qt/manuscripttext.h), [manuscripttext.cpp](src/qt/manuscripttext.cpp) | Converts between manuscript text and Qt blocks, preserves literal reserved characters and maps edits and selections across folded rows. |
| [manuscriptspacing.h](src/qt/manuscriptspacing.h) | Normalizes inserted horizontal spaces and trims terminal blank lines for manuscript output. |
| [manuscriptcase.h](src/qt/manuscriptcase.h) | Provides full Unicode case folding with an ASCII fast path for manuscript comparisons. |
| [manuscriptnumbers.h](src/qt/manuscriptnumbers.h) | Formats grouped counts and fixed-point values for the display locale. |
| [textkeys.h](src/qt/textkeys.h) | Recognizes printable AltGr and macOS Option input so the editor can distinguish composed text from shortcuts. |
| [wordselection.h](src/qt/wordselection.h), [wordselection.cpp](src/qt/wordselection.cpp) | Computes word-selection boundaries for a pointer gesture and for the keyboard caret. |
| [vimotion.h](src/qt/vimotion.h), [vimotion.cpp](src/qt/vimotion.cpp) | Parses suffix-count movement commands and computes destinations for graphemes, words, lines, wrapped rows and literal searches. |
| [viselection.h](src/qt/viselection.h), [viselection.cpp](src/qt/viselection.cpp) | Manages the live selection preview, command text, input-method composition, acceptance and restoration on cancel. |
| [documentstore.h](src/qt/documentstore.h), [documentstore.cpp](src/qt/documentstore.cpp) | Queues revisioned saves, moves disk work off the GUI thread and coordinates recovery, conflicts and closing. |
| [manuscriptpath.h](src/qt/manuscriptpath.h) | Compares identities of existing manuscripts and normalizes prospective save paths for duplicate detection. |
| [textcompanion.h](src/qt/textcompanion.h), [textcompanion.cpp](src/qt/textcompanion.cpp) | Locks UTF-8 companion files, detects changes against the last read and atomically writes or carries them to a new path. |
| [manuscriptoptions.h](src/qt/manuscriptoptions.h), [manuscriptoptions.cpp](src/qt/manuscriptoptions.cpp) | Reads explicit legacy conversion flags, carries authored companion data through draft and Save As, applies styles and opens startup-backup comparison. |
| [backupcomparison.h](src/qt/backupcomparison.h), [backupcomparison.cpp](src/qt/backupcomparison.cpp) | Compares live paragraphs with the startup backup and displays changed passages side by side. |
| [fileconversion.cpp](src/qt/fileconversion.cpp) | Presents import/export choices and encoding previews and connects conversions to the document session. |
| [documentformats.h](src/qt/documentformats.h), [documentformats.cpp](src/qt/documentformats.cpp) | Defines the import/export formats and dispatches text conversion, fixed-width handling, PDF and Qt document I/O. |
| [formatprose.cpp](src/qt/formatprose.cpp) | Translates manuscript headings, text and emphasis to and from rich-text document form. |
| [officeformats.cpp](src/qt/officeformats.cpp) | Reads Office XML from ZIP entries and writes DOCX and ODT containers with paragraphs and styles. |
| [rtfimport.cpp](src/qt/rtfimport.cpp) | Interprets RTF input for import into an editable document. |
| [pdfimport-macos.mm](src/qt/pdfimport-macos.mm) | Extracts text from PDF pages on macOS using PDFKit. |

### Navigation, search and writing tools

| File | Purpose |
| --- | --- |
| [navigation.h](src/qt/navigation.h), [navigation.cpp](src/qt/navigation.cpp) | Builds the current-piece and visit panels, tracks back/forward positions, and presents Genres or Titles with mode-specific, multiline shortcut hints. |
| [crumbtitlelabel.h](src/qt/crumbtitlelabel.h), [crumbtitlelabel.cpp](src/qt/crumbtitlelabel.cpp) | Displays a two-line preview of the current title and opens the complete title. |
| [titleoutline.h](src/qt/titleoutline.h), [titleoutline.cpp](src/qt/titleoutline.cpp) | Builds the generic heading tree, supports document or alphabetical order, and follows the active heading. |
| [panelsearch.h](src/qt/panelsearch.h), [panelsearch.cpp](src/qt/panelsearch.cpp) | Provides in-place list and tree search, keyboard traversal and activation for sidebar panels. |
| [searchengine.h](src/qt/searchengine.h), [searchengine.cpp](src/qt/searchengine.cpp) | Matches literal text and regular expressions, maps offsets, expands captured text and plans replacements. |
| [searchpanel.h](src/qt/searchpanel.h), [searchpanel.cpp](src/qt/searchpanel.cpp) | Presents Find, Replace and number navigation, handles focus, and indexes, highlights and previews matches for the active document. |
| [searchtext.h](src/qt/searchtext.h), [searchtext.cpp](src/qt/searchtext.cpp) | Maps visible prose and complete logical cells to literal document positions and per-line highlight fragments for Find, Replace, and spelling review. |
| [searchhistory.h](src/qt/searchhistory.h), [searchhistory.cpp](src/qt/searchhistory.cpp) | Persists queries with their search options and imports earlier history entries. |
| [bookmarkanchors.h](src/qt/bookmarkanchors.h), [bookmarkanchors.cpp](src/qt/bookmarkanchors.cpp) | Tracks named bookmarks through edits and undo and relocates moved lines by their saved text and neighbors. |
| [bookmarkfile.h](src/qt/bookmarkfile.h), [bookmarkfile.cpp](src/qt/bookmarkfile.cpp) | Reads, migrates and atomically writes the versioned JSON bookmark companion with conflict checks, and manages bookmark names and categories. |
| [bookmarks.h](src/qt/bookmarks.h), [bookmarks.cpp](src/qt/bookmarks.cpp) | Connects the bookmark manager and editing dialogs to the active manuscript and its save lifecycle. |
| [dailycount.h](src/qt/dailycount.h), [dailycount.cpp](src/qt/dailycount.cpp) | Maintains daily crumb identities or net word baselines and checkpoints them across saves and reopened documents. |
| [statisticsdialog.h](src/qt/statisticsdialog.h), [statisticsdialog.cpp](src/qt/statisticsdialog.cpp) | Displays manuscript count, word total and average and copies the figures to the clipboard. |
| [todaycountdialog.h](src/qt/todaycountdialog.h), [todaycountdialog.cpp](src/qt/todaycountdialog.cpp) | Provides keyboard-accessible adjustment of the daily count. |
| [synonymentry.h](src/qt/synonymentry.h) | Holds the aliases in a Character or Recurring group and its exclusion flag for autocomplete. |
| [synonymfile.h](src/qt/synonymfile.h), [synonymfile.cpp](src/qt/synonymfile.cpp) | Parses and writes quoted, comma-separated alias groups in the Characters and Recurring companions and applies edits and Save As. |
| [synonymmatch.h](src/qt/synonymmatch.h), [synonymmatch.cpp](src/qt/synonymmatch.cpp) | Indexes aliases for complete mentions, neighboring occurrences and name completion. |
| [synonympanel.h](src/qt/synonympanel.h), [synonympanel.cpp](src/qt/synonympanel.cpp) | Builds the Characters and Recurring panels and their menus and connects groups, genre occurrences and companion edits. |
| [synonymresults.h](src/qt/synonymresults.h), [synonymresults.cpp](src/qt/synonymresults.cpp) | Lists the matching passages for a group, shows its whole paragraph on hover with all hits in bold, refreshes results after edits and jumps to the chosen occurrence. |
| [synonymsettings.cpp](src/qt/synonymsettings.cpp) | Presents the marking and autocomplete preferences for names in the manuscript. |
| [synonymwriting.h](src/qt/synonymwriting.h), [synonymwriting.cpp](src/qt/synonymwriting.cpp) | Applies alias highlighting and inline suggestions, lets the writer choose a name and navigates occurrences. |
| [spellwords.h](src/qt/spellwords.h), [spellwords.cpp](src/qt/spellwords.cpp) | Loads the American English Hunspell data, identifies words and phrase exemptions, and supplies issues and suggestions. |
| [spellcheck.h](src/qt/spellcheck.h), [spellcheck.cpp](src/qt/spellcheck.cpp) | Coordinates spelling scans, correction at the caret, review, and persistence of a manuscript’s dictionary. |
| [spellreview.h](src/qt/spellreview.h), [spellreview.cpp](src/qt/spellreview.cpp) | Implements the review and manuscript dictionary dialogs and their actions. |
| [thesaurus.h](src/qt/thesaurus.h), [thesaurus.cpp](src/qt/thesaurus.cpp) | Locates the offline English thesaurus data and looks up a word’s senses and alternatives with MyThes. |
| [wordtools.h](src/qt/wordtools.h), [wordtools.cpp](src/qt/wordtools.cpp) | Provides selection and replacement from the thesaurus and constructs the Merriam-Webster lookup URLs. |
| [manuscriptlinks.h](src/qt/manuscriptlinks.h), [manuscriptlinks.cpp](src/qt/manuscriptlinks.cpp) | Resolves web-link hit ranges in UTF-16 text and opens validated browser targets. |
| [symbolcatalog.h](src/qt/symbolcatalog.h), [symbolcatalog.cpp](src/qt/symbolcatalog.cpp) | Loads and indexes the bundled symbol catalog for name, literal and Unicode code-point lookup. |
| [symbolpicker.h](src/qt/symbolpicker.h), [symbolpicker.cpp](src/qt/symbolpicker.cpp) | Displays the symbol grid, preview, search and favorites and inserts the selected character. |

### Tests and desktop fixtures

| File | Purpose |
| --- | --- |
| [test-crumb.c](tests/test-crumb.c) | Checks the C parser, field positions, first-line delimiters in text containing URLs and word counts against the native shell rule. |
| [test-storage.c](tests/test-storage.c) | Checks normalization, backups, conflicts, newline and BOM handling, and guarded publication of manuscript bytes. |
| [test-release-assets.py](tests/test-release-assets.py) | Checks that the README links to every versioned installer and that release staging, source parts and checksums agree. |
| [build-krohnkite.sh](tests/build-krohnkite.sh) | Builds the KWin tiling extension used by the native desktop tests. |
| [check-krohnkite.py](tests/check-krohnkite.py) | Drives writing and navigation in tiled Plasma windows and checks geometry, focus, text and native keyboard behavior. |
| [check-wayland.py](tests/check-wayland.py) | Sends desktop input through Weston and checks the native Wayland editor, selections, saves and manuscript bytes. |
| [sample-x11-paper.c](tests/sample-x11-paper.c) | Samples a pixel from an X11 window for active and inactive manuscript paper checks. |
| [gui-audit-x11.sh](tests/gui-audit-x11.sh) | Runs the native appearance audit in an X11 session with a window manager. |
| [gui-audit-windows11.ps1](tests/gui-audit-windows11.ps1) | Installs the x64 package and captures the native Windows 11 appearance audit and environment details. |
| [gui-audit.h](tests/qt/gui-audit.h) | Declares the shared capture, measurement and assertion interface for the native GUI audit. |
| [gui-audit-windows.cpp](tests/qt/gui-audit-windows.cpp) | Drives the editor’s windows, dialogs, searches and popups through their normal controls for cross-platform screenshots. |
| [test-gui-audit.cpp](tests/qt/test-gui-audit.cpp) | Runs the native audit, captures rendered views and reports contrast measurements and failed checks by theme. |
| [test-appearance.cpp](tests/qt/test-appearance.cpp) | Checks palettes, themed command icons and readable native prompts. |
| [test-bookmarks.cpp](tests/qt/test-bookmarks.cpp) | Checks bookmark persistence, conflicts, live anchors, outside edits and manager dialogs. |
| [test-documentstore.cpp](tests/qt/test-documentstore.cpp) | Exercises save revisions, in-flight writes, cancellation, conflicts, recovery and close decisions. |
| [test-editor.cpp](tests/qt/test-editor.cpp) | Exercises manuscript input, spacing, punctuation, editing, undo, selection and folded-marker behavior. |
| [test-layout.cpp](tests/qt/test-layout.cpp) | Exercises panel and column order and visibility, tiled versus floating windows and recovery after a display disappears. |
| [test-manuscriptoptions.cpp](tests/qt/test-manuscriptoptions.cpp) | Checks global mode preferences across manuscripts, Undo-preserving emphasis controls, and read-only startup-backup comparisons. |
| [test-model.cpp](tests/qt/test-model.cpp) | Checks mode detection, parsing, headings, numbering and counts. Can report per-line counts or whole-manuscript statistics for a file. |
| [test-navigation.cpp](tests/qt/test-navigation.cpp) | Exercises history, genre and title navigation, multiline shortcut hints, panel searches and keyboard selection. |
| [test-release31.cpp](tests/qt/test-release31.cpp) | Covers editing controls, import/export formats and session and draft restoration introduced around 3.1. |
| [test-resize.cpp](tests/qt/test-resize.cpp) | Measures completed paints during typing and resizing with large manuscripts and verifies the resulting text and caret. |
| [test-search.cpp](tests/qt/test-search.cpp) | Exercises literal and regex search, history, focus, previews, replacement and offsets across hidden headings. |
| [test-spelling.cpp](tests/qt/test-spelling.cpp) | Checks dictionary lookup, exemptions, review actions and companion persistence and failures. |
| [test-prettytable.cpp](tests/qt/test-prettytable.cpp) | Verifies grid parsing, widths, padding, Unicode display positions, wrapping, repair and row/column edits. |
| [test-tableediting.cpp](tests/qt/test-tableediting.cpp) | Exercises cell editing through real input events, including cursor movement, emphasis, smart lists, undo and raw views. |
| [test-tablecommands.cpp](tests/qt/test-tablecommands.cpp) | Drives the real Table menu, dialogs, availability, selection, sizing, deletion and conversion commands. |
| [test-officetables.cpp](tests/qt/test-officetables.cpp) | Covers native Word and OpenDocument table structure and cell content. |
| [test-tableexports.cpp](tests/qt/test-tableexports.cpp) | Verifies table representation and text preservation across document export formats. |
| [test-symbols.cpp](tests/qt/test-symbols.cpp) | Checks catalog lookups, symbol picker navigation, insertion and favorites. |
| [test-synonyms.cpp](tests/qt/test-synonyms.cpp) | Tests alias-group grammar, persistence, overlap matching, panel behavior and the full, scrollable occurrence hint. |
| [test-synonymwriting.cpp](tests/qt/test-synonymwriting.cpp) | Exercises name suggestions, completion, highlighting and navigation while writing. |
| [test-vi.cpp](tests/qt/test-vi.cpp) | Tests movement parsing, previews, input methods, selection across folded or wrapped rows, and restoring the caret and viewport. |
| [test-window.cpp](tests/qt/test-window.cpp) | Exercises commands and focus through the main window, including tabs, recovery, dialogs and duplicate manuscript paths. |
| [test-wordtools.cpp](tests/qt/test-wordtools.cpp) | Checks word selection, thesaurus actions and dictionary web targets. |

### Vendored MyThes engine

| File | Purpose |
| --- | --- |
| [.gitattributes](third_party/mythes/.gitattributes) | Preserves upstream whitespace conventions for the vendored source and license during Git checks. |
| [README.md](third_party/mythes/README.md) | Identifies the upstream revision, source files, license and separately staged word data. |
| [COPYING](third_party/mythes/COPYING) | Preserves the upstream MyThes license for redistribution. |
| [mythes.hxx](third_party/mythes/mythes.hxx), [mythes.cxx](third_party/mythes/mythes.cxx) | Declares and implements the vendored thesaurus lookup engine used by Crumb Writer. |
