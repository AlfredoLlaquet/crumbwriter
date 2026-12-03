<table>
  <tr>
    <td width="128" valign="middle">
      <a href="https://github.com/AlfredoLlaquet/bsd-first">
        <img src="data/bsd-first.svg" alt="BSD first" width="128">
      </a>
    </td>
    <td valign="middle">This application was built and tested on BSD first to make it run well on as many operating systems as possible.</td>
  </tr>
</table>

# Crumb Writer

Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**.

**Crumb Writer 4 lets you write prose in a what-you-see-is-what-you-get (WYSIWYG) editor and saves the manuscript as Pretty Text.** You see your chosen proportional font, titles at different sizes, bold, and italics as you write. Smart punctuation supplies curly quotes, apostrophes, em dashes, and ellipses. Smart lists prepare the next number and adjust later items as you edit. Open the saved UTF-8 file in any plain text editor with word wrap and you can read the manuscript as it stands.

That choice pays off long after the first draft. Your files stay small. You can search a folder full of documents for a half-remembered sentence or compare two drafts to see exactly which words changed. A publishing tool can use your chapter headings to build an ebook’s table of contents or turn each chapter into a page on a website. When you revise a sentence, it’s already in the source for the next edition. A separate export from DOCX or ODT is a step you can skip.

Crumb Writer is free for FreeBSD, OpenBSD, Linux, Windows, and macOS. [Choose a download and see how to install it](#download-crumb-writer).

Open **File → New File** to start a manuscript. Type a paragraph, press **Enter** for the next one, and use **Ctrl+S** to name and save the file. To give a line a title, choose its level in **Style** on the toolbar. **File → Open** returns to a saved manuscript. **Help → Crumb Writer Help** opens this guide offline.

The [Pretty Text guide](#pretty-text) shows the same passage in both views. **Help → Keyboard Shortcuts** (**F1**) lists the keys for your operating system. The [format specification](docs/Pretty-Text-Format.txt) is also in **Help → Pretty Text Format Specification**. For writing controls, see [direct text editing](#editing-pretty-text-directly), [title spacing](#title-spacing), [paragraph spacing](#paragraph-spacing), [opening an earlier manuscript](#opening-an-earlier-manuscript), [smart lists](#smart-lists), and [tables](#tables).

## Contents

- [Downloads and installation](#download-crumb-writer) · [FreeBSD](#install-and-update-on-freebsd) · [OpenBSD](#install-or-update-on-openbsd) · [Ubuntu and Debian](#install-and-update-on-ubuntu-or-debian) · [Windows](#install-or-update-on-windows) · [macOS](#install-or-update-on-macos)
- [Pretty Text](#pretty-text) · [Editing Pretty Text directly](#editing-pretty-text-directly) · [Format specification](docs/Pretty-Text-Format.txt) · [Title spacing](#title-spacing) · [Paragraph spacing](#paragraph-spacing) · [Earlier manuscripts](#opening-an-earlier-manuscript) · [Smart lists](#smart-lists) · [Tables](#tables)
- [Writing prose](#from-a-page-of-notes-to-a-whole-book) · [Finding words](#find-the-word-you-mean) · [Tracking characters and places](#keep-track-of-the-world-inside-your-writing)
- [Document files](#what-travels-with-your-document) · [Writing your own crumbs](#write-your-own-crumbs)
- [Import and export](#import-and-export) · [Plain text file format](#plain-text-file-format) · [Crumb mode](#writing-crumbs-in-crumb-mode) · [Generic mode](#writing-novels-and-other-prose-in-generic-mode)
- [Word counts](#how-words-are-counted) · [Tabs and sessions](#working-with-several-documents) · [Writing and navigation](#writing-and-navigation)
- [Find and replace](#find-and-replace) · [Characters, recurring terms and spelling](#characters-recurring-and-spelling) · [Statistics](#statistics-and-daily-count) · [Bookmarks and saves](#bookmarks-and-saves) · [Licenses](#licenses-and-credits)
- [Nerd Section](#nerd-section) · [Verify a download](#verify-a-download) · [Build on FreeBSD](#build-and-run-on-freebsd) · [OpenBSD](#build-and-run-on-openbsd) · [Ubuntu](#build-and-run-on-ubuntu) · [Source and testing](#source-and-testing)

## Download Crumb Writer

Choose the Crumb Writer **4.0** download for your system. The release page also includes checksums, signed build records, and the sources for bundled dependencies. [Crumb Writer 4.0 release](https://github.com/AlfredoLlaquet/crumbwriter/releases/tag/v4.0)

| Intended compatibility | Release checks | Download |
| --- | --- | --- |
| FreeBSD 15.x, amd64 | 15.1 | [crumbwriter-4.0_3-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/crumbwriter-4.0_3-FreeBSD-15-amd64.pkg) |
| FreeBSD 14.x, amd64 | 14.4 and 14.5 | [crumbwriter-4.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/crumbwriter-4.0-FreeBSD-14-amd64.pkg) |
| OpenBSD 8.0, amd64 | 8.0 | [crumbwriter-4.0.tgz](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/crumbwriter-4.0.tgz) |
| Ubuntu 24.04 LTS, amd64 | 24.04 | [crumbwriter_4.0-ubuntu24.04_amd64.deb](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/crumbwriter_4.0-ubuntu24.04_amd64.deb) |
| Ubuntu 26.04 LTS, amd64 | 26.04 | [crumbwriter_4.0-ubuntu26.04_amd64.deb](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/crumbwriter_4.0-ubuntu26.04_amd64.deb) |
| Debian 13, amd64 | 13 (trixie) | [crumbwriter_4.0-debian13_amd64.deb](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/crumbwriter_4.0-debian13_amd64.deb) |
| Windows 10 version 1903 or later and Windows 11, x64 | Windows Server 2025 (x64) and Windows 11 on Arm (x64 emulation) | [CrumbWriter-4.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/CrumbWriter-4.0-Windows-x64-Setup.exe) |
| macOS 15 or later, Apple silicon and Intel | macOS 15 on both CPU architectures | [CrumbWriter-4.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/CrumbWriter-4.0-macOS-Universal.dmg) |

**FreeBSD 15 development build.** Crumb Writer 4.1.3, package revision 2, was built and tested on FreeBSD 15.1 amd64. Sign in to GitHub, download the ZIP, and extract the package. Run this command as root to install it or upgrade an earlier version. [Download the 4.1.3_2 package (ZIP)](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47175911066/artifacts/15762515347) · [FreeBSD 15.1 build and tests](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47175911066)

~~~sh
pkg install ./crumbwriter-4.1.3_2-FreeBSD-15-amd64.pkg
~~~

### Install and update on FreeBSD

**First installation.** Download the FreeBSD package above for a 64-bit Intel or AMD computer running FreeBSD 15.x or 14.x. From the directory containing the download, run the following as root. The leading `./` tells `pkg` to install the file you downloaded. It obtains dependencies from your configured FreeBSD repositories.

~~~sh
pkg install ./crumbwriter-4.0_3-FreeBSD-15-amd64.pkg
~~~

On FreeBSD 14.x, use `crumbwriter-4.0-FreeBSD-14-amd64.pkg` in the install command. On FreeBSD 15, `pkg query %v crumbwriter` reports `4.0_3`. This package upgrades the earlier 4.0 test builds, including `4.0_2`. The editor reports version 4.0.

Open the desktop application launcher, type **Crumb Writer**, and press **Enter**. Press **Ctrl+O** to open a document. The next time you start the editor, it restores your open windows and tabs. **Help → About Crumb Writer** shows the installed version.

**Update.** Save your writing and close the editor. Download the newer package from the latest release and repeat the install command with the new version in its filename. To uninstall, run `pkg delete crumbwriter`. Your documents and their companion files stay where you saved them.

### Install or update on OpenBSD

Download the OpenBSD package into its own folder and verify it with the release checksum or attestation. Open a terminal in that folder. As root, run the first command for a new installation or the second for an update. Only that folder is trusted for the independently distributed package. OpenBSD supplies the signed dependencies from its usual mirror.

~~~sh
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add "$PWD/crumbwriter-4.0.tgz"
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add -u "$PWD/crumbwriter-4.0.tgz"
~~~

Launch **Crumb Writer** from the application menu or run `crumbwriter` in a graphical session. To remove the package, run `pkg_delete crumbwriter` as root.

### Install and update on Ubuntu or Debian

The published 4.0 release has the distribution-specific downloads listed above. The next Linux release will provide one x86_64 Flatpak. Once that bundle is published, install it with `flatpak install --user ./CrumbWriter-4.1.3-Linux-x86_64.flatpak` and start it from the application menu or with `flatpak run org.thecrumbs.CrumbWriter`. The first installation may download the shared runtime.

**First installation.** Choose the package corresponding to the Ubuntu or Debian version installed on your 64-bit Intel or AMD computer. The example uses Ubuntu 24.04 LTS. In the directory containing the file, run the following commands. APT installs Crumb Writer and its dependencies, including the US English spelling and thesaurus data.

~~~sh
sudo apt update
sudo apt install ./crumbwriter_4.0-ubuntu24.04_amd64.deb
~~~

For Ubuntu 26.04, use `crumbwriter_4.0-ubuntu26.04_amd64.deb` in the command. On Debian 13, use `crumbwriter_4.0-debian13_amd64.deb`.

Open **Crumb Writer** from the desktop application menu. Use **Ctrl+O** to open a file and **F1** for the searchable keyboard guide.

**Update.** Close the editor, download the newer `.deb`, and run `sudo apt install ./` followed immediately by the new filename. Each new version comes from the GitHub release page. To uninstall the app, run `sudo apt remove crumbwriter`.

**Switching from a source build.** A previous Ubuntu `sudo make install` normally placed an executable in `/usr/local/bin`. If the launcher still opens that copy, check `command -v crumbwriter`. When it reports `/usr/local/bin/crumbwriter`, close the editor and rename that old executable with `sudo mv /usr/local/bin/crumbwriter /usr/local/bin/crumbwriter-source`. The packaged executable is `/usr/bin/crumbwriter`. A personal installation in `~/.local/bin` can take precedence the same way.

### Install or update on Windows

1. Download the Windows installer. For confirmation that the file came from this repository, [verify the download](#verify-a-download).
2. Open the installer. It installs for the current account and provides a Start menu entry. Setup also offers a desktop shortcut, a **View License** button, and the option to list Crumb Writer under **Open with** for text files while preserving the current default editor. Open **Crumb Writer** from Start.
3. To update, close the editor and run the newer installer. To uninstall, select **Crumb Writer** under **Settings → Apps → Installed apps** (**Apps & features** on Windows 10). Your documents, their companion files, and your personal settings stay in place.

The installer has no Windows publisher certificate. SmartScreen may display **Windows protected your PC** or an unknown publisher. After verifying the file, **More info → Run anyway** allows this installation where Windows policy offers that choice. [Microsoft’s guide to SmartScreen](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)

### Install or update on macOS

1. Download the Mac disk image. The same file runs natively on Apple silicon and Intel Macs. [Verify the download](#verify-a-download).
2. Open the disk image in Finder and drag **Crumb Writer** to **Applications**. With the keyboard, select the app in the disk image, press **Command+C**, open Applications with **Command+Shift+A**, and press **Command+V**. Eject the disk image and open the installed copy.
3. The app carries an ad hoc signature and has no Apple notarization. On the first launch, Gatekeeper may ask for approval. After attempting to open the verified app, open **System Settings → Privacy & Security**, locate the notice for **Crumb Writer**, and choose **Open Anyway**. This grants an exception to this copy of the app. [Apple’s guide to opening downloaded apps](https://support.apple.com/en-us/102445)
4. To update, quit Crumb Writer and replace the application with the newer copy. To uninstall, move the application to Trash. Your documents and their companion files stay where you saved them.

## From a page of notes to a whole book

**Generic mode** is where you write novels, short stories, memoirs, essays, and articles. The same tools suit a lecture series, a speech, a research journal, interview notes, meeting minutes, a project proposal, a software specification, a technical manual, or the checklist you need this afternoon.

Choose a title style on any line to put it in the **Titles** outline. Select *borrowed* and press **Ctrl+K** for italics, or select a name and press **Ctrl+B** for bold. Between **Font** and **Style**, the **B** and *I* checkboxes turn bold and italics on or off. With just the caret, either checkbox sets that style for what you type next.

## Find the word you mean

American English spell check flags possible mistakes as you write, suggests corrections, and remembers the words you add to the document’s own dictionary. When a word is spelled perfectly and still feels wrong, **F7** opens an offline thesaurus. Alternatives are grouped by meaning, and **Enter** puts your choice straight into the sentence.

For a closer look, put the cursor on a word or select a phrase. Press **Ctrl+Shift+L**, release the keys, then press **D** for its Merriam-Webster dictionary entry, **S** for that entry’s synonyms section, or **T** for the thesaurus. Your browser opens at the reference you chose, with the word already looked up.

## Keep track of the world inside your writing

Suppose chapter one introduces *Mara Vale*, chapter eight calls her *the night clerk*, and halfway through chapter sixteen you want to reread her last appearance. Give Mara one entry in **Characters** with both names. From either name, **F6** takes you to the previous mention under either identity. You can also see every occurrence with the surrounding passage. **Alt+Left** brings you back to the sentence you were writing.

**Recurring** does the same for places, objects, organizations, and ideas. In a software specification, *emergency stop* and *E-stop* can belong to one entry. In a novel, *the spare key* and *the brass key* can belong to another. Both lists can quietly underline familiar terms and suggest their completion as you type.

**Titles** shows which section you’re in and lets you jump to another. **Visit History** brings back the paragraph you were editing a few minutes ago. For a place you want to find again next month, give it a **bookmark** with a category and a name, such as **Revision → Who gave Mara the key?** The bookmark follows the passage when you add or remove paragraphs above it.

## What travels with your document

The writing itself lives in one file. As you use the editor’s other tools, Crumb Writer keeps their information in readable companion files beside it. For a document called `Harbor.txt`, these are the files you’ll see.

| Companion file | What it keeps |
| --- | --- |
| `Harbor.txt.characters` | People and the names they go by |
| `Harbor.txt.recurring` | Recurring subjects and their alternate names |
| `Harbor.txt.bookmarks` | Named places to return to, organized by category |
| `Harbor.txt.dictionary` | Words you want the spelling checker to recognize in this document |
| `Harbor.txt.config` | Settings carried over from earlier versions |

Send `Harbor.txt` to someone who wants to read it. Take the companions along when you move to another computer and want your names, vocabulary, and bookmarks to come with you. By default, Crumb Writer saves as you work and makes a dated backup when you open an existing document.

## Write your own crumbs

A crumb is a short literary piece. It might be a story, a poem, a joke, or an observation that says everything it needs to in a single sentence. Alfredo Llaquet-Alsina created the form and encourages everyone to write crumbs of their own. Your collection can have its own voice, its own recurring genres, and even its own word for a crumb.

In **Crumb mode**, press **Ctrl+N** to start your next piece. Each crumb has a numbered header, a title, and a body. It occupies one line in the plain text file and wraps comfortably on screen. The side panel shows its title and word count, and the **Genres** list keeps track of any series you develop. If your last haiku was *Haiku #17*, choose *Haiku* and Crumb Writer starts *Haiku #18*, even if it happens to be crumb 250 in your collection.

Alfredo’s collection is one example of what that plain text file can become. It powers the Crumb Reader at TheCrumbs.org, where readers can browse, search, and share a link to any individual piece. [Read the first crumb](https://www.thecrumbs.org/Reader/?crumb=1)

## Import and export

**File → Import** opens an editable, untitled copy. The supported inputs are DOCX, ODT, Markdown, HTML, RTF, PDF with a text layer, and ordinary or fixed-column text in a choice of encodings. Headings, paragraphs, emphasis, lists, and editable table cells are recovered where the source supplies them. A scanned PDF needs OCR first. Check the reading order of a PDF that uses several columns.

When opening a text file, Crumb Writer offers import if more than half of the eligible prose lines show a common wrap width, the bytes suggest another encoding, or a file signature identifies a different format. The prompt says what it found. Choose **Import…** to examine the preview, **Open as text** to keep the original line breaks, or **Cancel** to return to the current document. When bytes admit more than one interpretation, choose the encoding that makes the words in the preview read correctly. Opening non-UTF-8 text this way preserves its physical lines. Subsequent native saves write UTF-8. Import creates a new manuscript and leaves the input file intact.

In the text import dialog, **Fixed cols.** joins consecutive wrapped lines into one paragraph. Blank paragraphs, marked headings, dividers, Pretty Text table rows, separate list items, and Crumb records keep their boundaries. Leave the box clear to preserve deliberate breaks in verse. An underline made of three or more matching strokes beneath a title can supply its style. For example, an underline of equals signs produces a Main Title, while hyphens produce Title 1. Review the converted text before saving it under a new name.

**File → Export** writes a separate copy. DOCX, ODT, HTML, and PDF use the writing font and size, heading hierarchy, bold, italics, and dividers, even when **Show pretty text** is active. The receiving device needs the selected font for editable formats. PDF export checks the font’s embedding permissions. For legacy text, choose a code page. If it cannot represent a character, the export stops before replacing the destination. **Fixed-width text** defaults to 80 columns. Enter another width in **Columns** when required. In fixed-width prose, one space after a period expands to two. Tables retain their own column widths and punctuation. Ordinary **Save** keeps the native UTF-8 manuscript and its companion files.

| Table export | What you get |
| --- | --- |
| Word (DOCX), OpenDocument (ODT), HTML | A table with editable cells, the selected borders, and proportional column widths. Editing the exported cells and importing the document brings back the edited contents. |
| PDF | A printable grid fitted to the page, with selectable cell text. |
| Markdown | The exact Pretty Text grid inside a fenced code block. Markdown readers display the columns in a fixed-width font. |
| Plain text, fixed-width text | The literal Unicode grid, including its padding and borders. Use UTF-8 for all four border styles. |

## Writing Crumbs in Crumb Mode

Each crumb has three parts on one line of the file. The first colon ends the **header**, and the second ends the **title**. Everything after the second colon is the **body**, which can contain more colons. The header consists of the collection’s **label**, a space, and the crumb’s **number**. Start at 1 so that crumb 200 occupies line 200. You can leave the title, the body, or both empty.

Start the first line with the title of your collection, immediately followed by `//` and the first crumb. Give the collection a distinctive label of its own. Here the collection is *Cranolos - Manolo’s Crumbs*, its label is `Cranolo`, and its first piece is *The Inspector*.

~~~text
Cranolos - Manolo’s Crumbs//Cranolo 1: The Inspector: A goose audits the moon for bumps.
Cranolo 2: Night Audit #1: The tide submits its receipts.
Cranolo 3: Night Audit #2: One receipt smells of salt.
~~~

The third piece is both **Cranolo 3** and **Night Audit #2**. Its header number gives its place in the collection. Its genre number counts only the pieces in the *Night Audit* series. Type `Night Audit #` in a later title to continue from the nearest earlier occurrence. To start the next piece in the series at the end of the file, press **Ctrl+Shift+4**, type part of the genre name, and press **Enter**. The editor fills in the header and title and puts the cursor at the start of the body. **Ctrl+N** starts a crumb with an empty title. If a header number differs from its line number or a genre number falls out of sequence, the digits appear in bold red. **F4** takes you to the next numbering warning.

On screen, the header is italic, the title is bold, and the body uses your chosen writing font. **Tab** moves between titles and bodies. **Ctrl+Down** moves to the next crumb. **Ctrl+Q** selects and copies the current piece, leaving out the collection title on line 1. Each new piece appears immediately in **Visit history**. Its entry updates as you type the title. Two pieces with the same title still have separate entries.

To start your own collection in a blank document, type its title followed immediately by `//`. Press **Ctrl+N** to create the first header on that same line. Replace the default label, `Crumb`, with your own. The editor reuses it for the next piece.

See how line 1 of Alfredo Llaquet-Alsina’s `Crumbs.txt` becomes *The Game* in the official Crumb Reader. The site reads the same plain text file, checks the numbers against the lines, and displays each piece with its title and body. A reader can open a link to that piece, mark it as a favorite, or search the rest of the collection. [Source text, line 1](https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Crumbs.txt#L1) · [Reader code](https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Reader/core.js) · [Read *The Game*](https://www.thecrumbs.org/Reader/?crumb=1)

## Writing Novels and Other Prose in Generic Mode

Press **Enter** when you finish a paragraph. Put the next paragraph on the next line. A long paragraph wraps as you write and reflows when you resize the window. A blank line can mark a pause in an essay or a scene break in a novel. The same plain text file can take a book from its first draft through editing to publication.

### Pretty Text

Pretty Text uses ordinary characters in the manuscript to show titles, bold, italics, and dividers. Each paragraph occupies one physical line. The following passage shows the literal source.

~~~text
━ The Ferry
— Last crossing
“Don’t lose the «red» case,” she said. “It’s ‹fragile›.”
~~~

In the writing view it reads as follows, with the Main Title larger than Title 1.

> # The Ferry
>
> ## Last crossing
>
> “Don’t lose the **red** case,” she said. “It’s *fragile*.”

Any line can be Regular Text, Main Title or Title 1–5. Choose **Format → Style**, use the toolbar, or press **Ctrl+Shift+K**, release the keys, and press **0**, **M**, **1**, **2**, **3**, **4** or **5**. A manuscript can contain several Main Titles. Main Title keeps the largest type wherever you put it and shares the top outline level with Title 1. Choosing a title immediately gives the line and caret its title size, even before you type. The writing view hides each prefix. In the file, the following six lines show all heading styles.

~~~text
━ Main Title
— Title 1
– – Title 2
– – – Title 3
– – – – Title 4
– – – – – Title 5
~~~

Double guillemets enclose bold and single guillemets enclose italics. Both `«‹quietly›»` and `‹«quietly»›` give the same words both styles. Paired emphasis stays within one paragraph. Empty, crossed, and unmatched pairs remain literal. With a selection, **Ctrl+B** or **Ctrl+K** adds the style to the selection, or removes it if the entire selection already has it. With only a caret, the command sets the style of the next text typed. Crumb Writer preserves the author's inline-footnotes such as `‹{a note}›`.

Copying from the writing view puts the visible words on the clipboard. Pasting there uses those words. To copy and paste a passage with its exact Pretty Text markers, use **Show pretty text**.

In the writing view, use quotation marks for dialogue. Pretty Text uses « and » for bold text and ‹ and › for italic text. If a paste contains one of these characters, the editor names it and explains its purpose. In Generic mode it also explains when a paste would start a title or create a divider. An em dash inside prose, as in *word—word*, is ordinary punctuation. To paste the characters directly, choose **View → Show pretty text** and paste again.

**Edit → Insert divider** (**Ctrl+Shift+H**) draws a divider across the writing area. The **Divider** button beside **Style** stays pressed while the caret is on a divider. An empty paragraph becomes the divider. In a paragraph containing words, the divider goes after the paragraph if the caret is on its last visual row, or before it otherwise. Inserting again on a divider adds another. Divider insertion is unavailable on a regular line that has a title’s before or after height, even when it contains words.

The caret can stop on each divider. A selected divider shows four pixels of the paragraph selection color above the stroke and four below it. Typing there starts prose immediately below it. **Edit → Delete divider**, Delete, Backspace, or releasing the pressed toolbar button removes the current divider. The source contains exactly 25 two-em dashes. Crumb Writer converts a complete 40-character divider from version 4.0 to 25 when it opens the manuscript. An ordinary save writes the shorter form. Dividers are omitted from **Visit History**.

~~~text
⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺⸺
~~~

### Editing Pretty Text directly

**View → Show pretty text** (**Ctrl+Shift+F9**) opens the same manuscript in a word-wrapped monospaced view. The typing, selection, clipboard, Find, and Replace commands use literal characters. **Delete** (**Supr** on a Spanish keyboard) removes the next character or the current selection. At the end of a paragraph it joins the next paragraph. Tabs, repeated spaces, trailing spaces, straight quotes, and blank paragraphs survive saving and switching views. List, punctuation, and formatting automation is suspended. Choose the source typeface and size under **Tools → Settings → Writing → Pretty Text font**. It starts at 12 pt in DejaVu Sans Mono on BSD and Linux, Consolas on Windows, and Menlo on macOS, with the system fixed-width font as fallback. The writing font controls disappear from the toolbar, and Bold, Italics, Style, and Divider are unavailable. Press Enter after `1. Apples` to insert a plain line break. Type `--` and two spaces and they stay exactly as entered. Switch back to see the same passage formatted again. Switching keeps your selection and undo history. Rich exports use the writing-view presentation.

The complete [Technical Specifications of the Pretty Text Format](docs/Pretty-Text-Format.txt) are also available offline under **Help → Pretty Text Format Specification**. Open it to find or copy literal examples.

### Title spacing

Open **Tools → Settings → Generic mode** to set the blank lines before and after titles. Both switches start on. Each line starts at **60% of regular text height**. The settings apply to all your manuscripts.

Applying a title style to a regular paragraph inserts an editable blank on each enabled side. If the preceding line is blank and directly follows another title, the two titles share that blank. Changing an existing title’s level keeps its surrounding lines. Returning a title to Regular Text also keeps those lines.

With one regular line between two titles, the lower title’s **before** height takes priority when enabled. Otherwise the upper title’s enabled **after** height applies. With two or more intervening lines, each title affects only its immediate neighbor. The same size and red writing color apply if you type into that neighboring line. An empty line under the caret shows the hint **Leave this line blank for title spacing.** The text you type is part of the manuscript. The hint is visible only in the editor.

### Paragraph spacing

In **Tools → Settings → Generic mode**, **Auto blank line after paragraph** starts on. Press **Enter** after a paragraph or a title to insert two line breaks. This leaves an empty line between paragraphs and places the caret at the start of the next one. **Blank line height** sets the height of empty lines outside the title-spacing positions. The default is **60% of regular text height**. With regular text 20 pixels tall, the separator is 12 pixels tall. The new paragraph opens at the regular writing size immediately. A proposed list number or asterisk and the caret share the same baseline. **Show pretty text** always lets you enter individual line breaks directly. When you move to an existing blank line, its caret has the configured blank-line height. It grows to the writing height when you begin typing. The new paragraph opened with Enter starts at writing height immediately. If you leave it empty and come back, it uses blank-line height.

In **Tools → Settings → Crumb mode**, **Space after paragraph (% of regular text height)** sets the on-screen gap after each crumb. The default is **25%**. With a 20-pixel writing font, that gives a 5-pixel gap. Each crumb still occupies one physical line in the file.

### Opening an earlier manuscript

**File → Open** opens the manuscript as written. For a manuscript from an earlier edition that used underlined title markers and different italics, choose **File → Open as earlier Crumb Writer manuscript**. The file-type selector can identify the original edition if you know it. Existing `.fmt` files are ignored. Spacing preferences belong to the application.

Explicit conversion translates the earlier title and italic markers, keeps the original paragraph breaks, and moves bookmarks with their text. **Save** commits the conversion. **Save As** creates a converted copy.

### Smart lists

**Tools → Settings → Generic mode → Smart lists** enables continuation and recalculation. **Number titles in smart lists** extends it to headings. Enter after an item proposes the next label. Typing accepts it, and typing or pasting a marked item uses its marker once. Enter or Backspace dismisses an unused proposal. **Edit → Continue list** (**Ctrl+Shift+Enter**) can request one continuation manually.

Bullets repeat their original marker. Numbered lists keep their punctuation, capitalization, and minimum digit width. For example, `(09)` continues as `(10)`, `Z.` as `AA.`, and `iii.` as `iv.`. A list continues across any number of empty lines, including the blank inserted by Enter. A line of ordinary prose ends a body list. A new heading, rule, or incompatible marker also ends it. Opening a document preserves its written numbering. Clear **Smart lists** to suspend both forms of automatic numbering, or clear only **Number titles in smart lists** to continue body lists on their own.

| Edit | Resulting labels |
| --- | --- |
| Insert between 2 and 3 in 1, 2, 3, 4 | 1, 2, 3, 4, 5 |
| Delete item 3 from 1, 2, 3, 4, 5 | 1, 2, 3, 4 |
| After 1, 2, 3, supply 1 and add another | 1, 2, 3, 1, 2 |
| Insert above the first item in 1, 2, 3 | 1, 1, 2, 3 |

A numbered Title 2 reading `2. Clocks` can give its first Title 3 the number `2.1.`. The following Title 2 gets `3.`. After a Title 3 numbered `3.1.`, apply Title 3 to a blank line to see `3.2.` suggested, or apply it to an existing paragraph to put `3.2.` before its words. Escape dismisses the suggested number on a blank title. An explicit new starting number begins a separate sequence. Undo restores an edit and its renumbering together. Saved numbers, bullets, and smart punctuation are ordinary UTF-8 characters.

Deleting the first item of a sequence passes its starting value to the next surviving item. Splitting an item inside its text creates a sibling. To start over in the middle, type the new number in place of the proposed one. A parent’s number travels with its children. If `2. Clocks` becomes `3. Clocks`, its child `2.1. Springs` becomes `3.1. Springs`. An unnumbered heading begins its own section.

After editing with numbering suspended, **Edit → Recalculate branch** closes gaps in the current body list or heading section using its earlier numbering. **Edit → Recalculate whole document** extends this to the manuscript. Both preserve deliberate restarts. On a fresh open, the numbers in the file establish each starting value, including jumps you previously saved.

### Tables

In Generic mode, choose **Table → Insert Table** and enter the number of rows and columns, the border style, and the total width in Pretty Text. The default width is **120 character positions**, measured from the left outside border through the right outside border. The empty table is written directly into the manuscript. **View → Show pretty text** displays the actual grid.

| Border style | Appearance |
| --- | --- |
| Fine | Thin outer and inner lines |
| Thick | Heavy outer and inner lines |
| Mixed | Heavy outer frame with thin inner lines |
| Double | Double outer and inner lines |

Each cell has one padding space on the left and one on the right. A column with a text width of one therefore occupies three positions between its borders. Neighboring columns share a border. When you insert a table, its columns share the available text width as evenly as possible. Longer text wraps inside the cell, and the tallest cell sets the height of its row. Spaces you type, including trailing spaces, and line breaks stay in the cell when you reopen the file. Find, Replace, and spelling review follow whole words across column wraps.

The writing view wraps each cell to its width on screen using the normal writing font. Widening the window can turn eight screen lines into two. Saving keeps the column widths and line breaks dictated by the Pretty Text grid. The blue highlight covers the entire row across all its cells. Visit history shows one entry for each row you visit, previews its contents from left to right, and returns you to the last cell and caret position you visited there. Use **Change Table Width** for the whole grid and **Change Column Width** for the current column. In a multicolumn table, changing one column redistributes the remaining space among the others and keeps the total width. **Add Row** inserts below the caret’s row. **Add Column** inserts to its right. **Delete Row** and **Delete Column** remove their contents. **Delete Table** removes the entire grid and its text. **Convert Table to Normal Text** keeps the words in reading order, with one paragraph per former row.

**Tab** and **Shift+Tab** move between cells. The arrow keys move through the text first. At a cell edge, Left and Right move to the neighboring cell in reading order. Up and Down continue in the same column. A title marker entered in a cell is ordinary text. Bold and italics work across a wrap. Backspace removes the letter and keeps the surrounding text correctly styled. A smart list can continue within a cell and into the next cell down its column. A second column can have its own list.

Crumb Writer recognizes tables from their text. If a hand-edited grid has uneven padding or an incorrect junction and its cell boundaries are clear, the writing view can repair it. A block whose boundaries are ambiguous stays ordinary text with its original characters.

## How Words Are Counted

Start at the crumb’s header and count through the end of its body. Each group of characters between spaces counts as one word. Tabs and other whitespace also separate words, as does an em dash. A slash with an ordinary space on each side separates words and contributes nothing to the count. Hyphens and apostrophes stay with their words, so `moon-lit / sand—bank` counts as three. Punctuation standing on its own counts as a word, too. That’s why `Crumb 2: :` has three words.

When you’re on line 1, the word count in the side panel leaves out the collection title. The **word count for the whole document includes it**. In the Cranolos example, the first crumb has 11 words. Its full line has 15 because `Cranolos - Manolo’s Crumbs` adds four, including the hyphen with a space on each side. To get the average, the editor divides the document’s total word count by the number of recognized crumbs.

Generic mode uses the same rules for spaces, em dashes, and slashes surrounded by spaces. A web address keeps its slashes. In a recognized table the editor counts the writing inside the cells. Borders, padding, and wrapping add no words. **Manuscript Statistics** counts headings as nonblank paragraphs. It leaves blank lines and heading markers out of the paragraph count, word count, and average.

<a name="working-with-several-manuscripts"></a>

## Working with several documents

**Ctrl+O** opens a document in a tab. If it’s already open, you return to its tab, even in another window. Switch tabs with **Ctrl+Tab** and **Ctrl+Shift+Tab**. The panels follow the active document. Each tab keeps its own undo history, search, bookmarks, dictionary, selection, and scroll position. **File → New File** and **Window → New Tab** open a blank tab in the current window. **Ctrl+T**, the **+** beside the tabs, and a double-click on empty tab-bar space do the same. **Ctrl+Shift+N** opens another window. To put a document on a second monitor, use **Window → Move tab to new window**. Its editing history goes with it.

By default the next launch restores the windows, tab order, selected tab, caret and scroll positions, including retained untitled drafts. **Settings → Restore open windows and tabs at startup** controls this behavior. A missing file is reported while the remaining tabs reopen. **Ctrl+F4** closes a tab. **Ctrl+Shift+T** reopens the most recently closed saved document where you left it. **Alt+W** closes the window. If any documents still have changes waiting to be saved, the editor identifies them before closing. In the writing area, **Ctrl+W** deletes a word and **Ctrl+N** appends a crumb or paragraph.

The status line names a file while Crumb Writer opens, imports, or exports it. During session restoration it shows which tab is opening and the total number of tabs. When you ask it to recalculate list numbers, it identifies the scope of the calculation. Your usual status returns automatically.

## Writing and navigation

When inserting between two words, you can temporarily leave extra spaces around the caret. The editor tidies the gap once you finish editing it. In `first—second`, **Ctrl+Right** and **Ctrl+Left** stop on each side of the em dash.

In `north—south`, **Ctrl+Backspace** just after *south* deletes *south*, leaving the dash. Press it again immediately after the dash to remove the dash itself. **Ctrl+Delete** does the same on the right. Extending word movement with Shift selects to those same boundaries.

On a Mac, **Ctrl** means the physical **Control** key and **Alt** means **Option**. The usual **Command** shortcuts also work for New Window, Open, Save, Save As, Find, Select All, Cut, Copy, Paste, Undo, and Redo. **Command+,** opens Settings, **Command+W** closes the current window, and **Command+Q** quits the editor through its normal save confirmation. **Control+Shift+Space** starts movement selection when **Control+Space** switches input sources. **Control+Shift+B** adds a bookmark, **Control+Shift+F7** opens Bookmarks, and **Control+Shift+W** toggles Wrap in Find, leaving Option available for typing special characters. On keyboards whose top row controls media, hold **Fn** for function keys such as **F1**.

| Shortcut | Action |
| --- | --- |
| Ctrl+N | Append a crumb and start its body, or start a new paragraph at the end in Generic mode |
| Ctrl+1 | In Crumb mode, select the header and copy it in lowercase, such as `crumb 42` |
| Ctrl+2 | Select the word at the cursor, including internal apostrophes and hyphens |
| F7 | Look up the selected text or the word at the cursor in the offline English thesaurus |
| Ctrl+Shift+L, then D / S / T | Open the Merriam-Webster dictionary entry / its synonyms section / the thesaurus entry |
| Ctrl+Q | Select and copy the current crumb or paragraph. The selection leaves out its ending line break and, for crumb 1, the collection title |
| Ctrl+Y | Delete the current crumb or paragraph while writing |
| Ctrl+W | Delete the selection, word, or space at the cursor |
| Escape | Clear the text selection and close Find or Replace when open |
| Tab / Shift+Tab | Move between crumb titles and bodies, or between headings in Generic mode |
| Ctrl+Up / Ctrl+Down | Previous / next crumb or paragraph |
| Up / Down | Previous / next wrapped line, including virtual rows below the file |
| Home / End | Start / end of the wrapped line |
| Ctrl+Home / Ctrl+End | Start / end of the current crumb or paragraph |
| Ctrl+Page Up / Ctrl+Page Down | Start of file / end of last crumb or paragraph |
| Ctrl+Shift with Up, Down, Home, End, Page Up, or Page Down | Select to the corresponding line or file destination. Keep Shift held to extend or shrink from the same starting point |
| Ctrl+Space | Preview a movement selection from the cursor. Enter accepts it |
| Ctrl+Enter / Alt+Enter | Center the current visual line / place the current crumb or paragraph at the top |
| Ctrl+L | Go to a crumb by its header number or, in Generic mode, to a line by its number in the file |
| Ctrl+P / Ctrl+R | Start a plain text or regular expression search from the cursor |
| Ctrl+U | Open Insert Symbol with the search field focused |
| F5 in the writing area | Accept a suggested name ending or open a list of completions |
| F6 / Shift+F6 | Previous / next mention of a character, recurring term, or crumb genre |
| Ctrl+Shift+J / Ctrl+click | Open the web link, follow the numbered crumb reference, or find the previous mention of the name at that position |
| Ctrl+Shift+click | Find the next mention of the clicked name |
| F2 or Alt+Left | Go back to the exact writing position before a jump |
| Shift+F2 or Alt+Right | Go forward in the same history |
| F4 / Shift+F4 | Next / previous numbering warning, with the expected and actual numbers |
| Ctrl+Shift+3 / Ctrl+Shift+4 | Search Visit history / Genres or Titles |
| Shift+F7 | Change genre order (name or last number) or title order (document or alphabetical) |
| F9 / Shift+F9 | Show or hide navigation / synonym lists |
| Ctrl+Shift+F10 | Arrange panels and columns in the current window |
| Ctrl+Shift+1 / Ctrl+Shift+2 | Search Characters / Recurring |
| F8 / Shift+F8 | Next / previous spelling issue |
| Ctrl+Shift+D / Ctrl+Shift+I | Open Manuscript Dictionary / Manuscript Statistics for the current document |
| Ctrl+B / Ctrl+K | Toggle bold / italics |
| Ctrl+Shift+B / Alt+B | Add a bookmark / open Bookmarks (Ctrl+Shift+F7 to open on macOS) |
| Ctrl+Shift+C | Add the selection directly to Characters |
| Ctrl+Shift+R | Add the selection directly to Recurring |
| Ctrl+Shift+F8 | Confirm adding a flagged word to this manuscript’s dictionary |
| Ctrl+Shift+H | Insert a divider |
| Ctrl+Shift+F9 | Switch between the writing view and literal Pretty Text |
| Ctrl+Shift+K, then 0 / M / 1–5 | Apply Regular Text / Main Title / Title 1–5 |
| Ctrl+Shift+Enter | Request a list continuation |
| Ctrl+S / Ctrl+Shift+S | Save / Save As |
| Ctrl+Z / Ctrl+Shift+Z | Undo / redo a run of typing, Backspaces, or forward Deletes |
| Ctrl+Shift+N / Alt+W | Open a new window / close the current window from the writing area |
| Ctrl+, / F10 / F1 | Settings / File menu / searchable keyboard reference |
| Ctrl+. | Choose a spelling correction for the word at the caret |

Press **Ctrl+,** and choose **Appearance** to follow the desktop or select **Light** or **Dark**. The choice applies to the toolbar, search fields, lists, menus, and editor dialogs. The menu bar groups commands under **File**, **Edit**, **View**, **Format**, **Table**, **Navigate**, **Tools**, **Window** and **Help**. **F10** opens File. Beside **Find**, **Font** selects an installed family and the adjacent number sets its size. Next come the **B** and *I* checkboxes, **Style**, and the horizontal-line checkbox. A new installation uses 14-point Georgia on Windows, Charter on macOS and Noto Serif on BSD and Linux, with a system serif fallback. Existing font preferences take precedence. **Help → Crumb Writer Help** opens this guide offline. The three-line buttons beside **Characters** and **Recurring** open their list actions. A focused menu button opens with **Space**, **Enter**, or **Down**. **Escape** closes the menu.

A faint tint of your desktop accent color follows the current crumb or paragraph across all its wrapped lines. When another window becomes active, the writing area turns a softer gray. You can use the panels or search field and keep the active writing colors. Change the writing font and size in **Settings**. The middle of the status bar links to **Read Alfredo Llaquet-Alsina’s Crumbs at TheCrumbs.org**. In a narrow window or during a movement command, the writing status takes that space. You can also reach the site through **Help → Open TheCrumbs.org**.

Smart punctuation starts enabled under **Tools → Settings → Writing**. Straight quotes become opening and closing quotation marks in dialogue. For example, `don't` becomes `don’t`, `north--south` becomes `north—south`, and `Wait...` becomes `Wait…`. A single hyphen in *well-read* stays a hyphen. Pasted punctuation is preserved. Pasting turns tabs and repeated spaces into single spaces and trims trailing spaces in one undo step. When you backspace over the last word of a line, the space before it stays at the cursor so you can type a replacement, even through an autosave. Leaving the paragraph settles pending spaces in the writing view. Show pretty text preserves the whitespace you enter.

Consecutive typing forms one undo step, including spaces, pauses, automatic punctuation, and live saves. Repeated presses of **Backspace** or of **Delete** each form one step as well. Moving the cursor, pressing **Enter**, pasting, or switching between typing and deletion starts another step.

**Settings → Writing → Copy deleted text to the clipboard** starts off. Turn it on to copy a selection you delete, a word you remove with **Ctrl+W**, or a whole crumb or paragraph you remove with **Ctrl+Y**. Backspacing through `goose` one character at a time keeps your previous clipboard entry. Holding down **Delete** does the same. **Cut** always copies. With deletion copying enabled, pasting over a selection puts the displaced passage on the clipboard, and Replace All collects the passages it replaces in document order. Your choice carries over when you upgrade.

Undo immediately after **Ctrl+N** returns the cursor, selection, and view to where they were before you added the new crumb or paragraph. Redo takes you back to the new writing position.

Hover over **Characters**, **Recurring**, **Visit History**, **Genres**, or **Titles** to see the shortcuts for the list. The headings and their search fields show one action per line with its shortcut in bold. Selecting a title in **Titles** brings it to the first line of the editing area. For example, **Ctrl+Shift+R** adds selected text to Recurring and **Ctrl+Shift+2** searches it.

**Visit History** shows crumb titles or the opening words of paragraphs. An empty crumb title appears as *Untitled*. Choose an entry to return to the cursor position you last used there.

### Insert a Unicode symbol

Press **Ctrl+U** to open **Insert Symbol**. Search for `outline heart`, `music`, a symbol itself, or a code point such as `U+2661`. The grid includes emoji, colored shapes such as 🔴 and 🔵, arrows, mathematics, music, and punctuation. Search for `red circle` or `blue circle` to find the colored dots. The four guillemets are reserved for bold and italic text and are omitted from this window. The preview shows the symbol in your writing font, along with its name and code point.

**Alt+S** or **Ctrl+F** focuses Search. **Alt+T** or **Ctrl+T** opens the theme selector. Press **Down** to enter the grid and browse with the arrows. **Enter** or a double-click inserts the symbol and closes the window. **Ctrl+Enter** inserts it and keeps the window open. **Ctrl+D** toggles a favorite, and **Escape** closes the window. Your favorites and recent symbols are available in every document on the same computer. Each symbol is ordinary text you can undo in one step. [Catalog and Unicode data notice](data/symbols.tsv)

### Arrange panels and columns

Use **View → Arrange Panels and Columns** or **Ctrl+Shift+F10** in a window with adjustable panels or columns. Select one, press **Space** to show or hide it, and use the move and size controls to adjust it. The editor remembers the arrangement for each kind of window on that computer. It also remembers the size of a floating window. If you use Krohnkite to tile two editor windows, each fits the space the window manager gives it.

**View → Restore Default Layouts** returns panels and columns to their original arrangements in all windows. Your writing preferences are stored separately.

### Live movement selections

Press **Ctrl+Space** in the writing area. Type a movement, add an optional count **after** it, and press **Enter** to keep the selection. The status bar shows the command. Each keystroke previews the selection from your original cursor position. For example, `j` selects into the next file line. Add `2` to select into the second line, or press **Backspace** to go back to one. **Escape** restores the original cursor and selection. You can correct an incomplete command or change a search that found nothing before pressing **Enter**.

| After Ctrl+Space | Selection destination |
| --- | --- |
| `j` / `k` | Next / previous physical line, at the same character column when it fits |
| `gj` / `gk` | Next / previous wrapped row, at the same horizontal position when it fits |
| `h` / `l` | One character left / right |
| `w` / `b` / `e` | Start of next word / start of a word backward / through the end of a word |
| `W` / `B` / `E` | Same word movements, treating each run of non-whitespace as a word |
| `0` / `^` / `$` | Beginning / first nonblank / end of the physical line |
| `gg` / `G` / `G42` | First line / last line / physical line 42 |
| `f-` / `t-2` | Through the next hyphen / up to the second hyphen. `F` and `T` search backward |
| `;` / `,` | Repeat the last accepted character find in its original / opposite direction |
| `qtext` / `Qtext` | Through the entire next / previous literal phrase, ignoring case |

After `q`, typing `t` finds the next *t*. Typing `h` extends the query to *th*. Add `*2` to preview the second occurrence, then press **Enter** to accept. `Qth*2` selects through the second preceding *th*. Escape a literal asterisk with `\*`, as in `qprice\*2` to find the literal text `price*2`. Use `\\` for a literal backslash. Character finds such as `t-2` can cross paragraph or crumb boundaries.

## Find and replace

**Ctrl+F** searches forward from the cursor. **Ctrl+G** searches backward from the same starting point. In a plain text search, typing immediately selects and centers the nearest match in that direction. As you type more letters, the search still starts where you first placed the cursor. **F3** repeats the search in the original direction. **Shift+F3** reverses it for one match.

**Ctrl+H** opens Find and Replace. Press it again to switch between **Find** and **Replace with**. You can replace plain text or text matched by a regular expression. **All…** previews the affected lines with before-and-after examples. **Apply all** makes the changes, and a single Undo reverses them.

| Find and Replace controls | Action |
| --- | --- |
| Ctrl+P / Ctrl+R / Ctrl+L | Plain text / regular expression / number navigation for the current mode |
| Ctrl+M / Ctrl+W / Alt+W | Toggle match case / whole words / wrap |
| Alt+Down | Open and focus recent searches |
| Enter / Shift+Enter in the query | Continue in the opening / opposite direction |
| Escape, including from the writing area | Close the search bar and clear the text selection |

Search starts case-insensitive, with wrap enabled. Regular expressions prefer the shortest match by default. For example, `“.*”` finds one quoted passage on a line, and `(?-U)“.*”` allows a match through the last closing quote. Recent queries include their search options. [PCRE2 syntax](https://www.pcre.org/current/doc/html/pcre2syntax.html) · [Pattern guide](https://www.pcre.org/current/doc/html/pcre2pattern.html)

## Characters, Recurring, and spelling

Select a word or phrase in one paragraph. **Tools → Add selection as character** (**Ctrl+Shift+C**) adds it to Characters. The next command, **Add selection as recurring** (**Ctrl+Shift+R**), adds it to Recurring. Each command reveals its list, selects the entry, and shows it as the first visible row in its existing list order. You can keep typing in the manuscript. Selecting a bold **Nora Vale** in the writing view adds the visible name. Selecting `«Nora Vale»` in Show pretty text includes the guillemets. An existing name or synonym in the chosen list is recognized when you invoke the command again. **Ctrl+Shift+F8** shows the flagged word at the caret and asks whether to add it to this manuscript’s dictionary. **Add** accepts that spelling throughout this manuscript. **Cancel** or Escape leaves it untouched.

In Crumb mode, **Tools → Shuffle genres** gives the alphabetical view a random order for this manuscript during this session. Filtering, changing tabs, and switching to numerical order and back preserve that order. Clear the option to restore the alphabetic list. Selecting it again draws a fresh order. Crumb and genre numbers stay as written.

**View → Characters** shows or hides the Characters list. Its initial state is hidden in Generic mode and shown in Crumb mode. Each mode remembers its own choice. One right-click on a character or recurring term opens that entry’s menu, even if a different entry is selected or the writing area has focus. From the menu you can edit or delete the entry, find every occurrence, or insert one of its names at the writing caret. Titles, genres and visit history offer the operations that apply to those entries.

Use **Ctrl+Shift+1** for **Search Characters** or **Ctrl+Shift+2** for **Search Recurring**. Type part of any name in an entry. The first match is highlighted, and all entries stay visible. **Up** and **Down** move between matches. From the search field or the list, **Enter** finds passages containing any of the entry’s names. To insert at the manuscript caret, press **Ctrl+Enter**, left-click the entry, or choose **Insert at caret** from its sidebar menu. A single name goes straight into the text. With several names, click the one you want or use the arrow keys and **Enter**. **Escape** closes the choice and returns you to the same place. Finding or inserting clears the sidebar search field.

Press **Insert** to add an entry. If you’ve selected text in the document, it appears in the new entry, selected so you can edit or replace it. Otherwise the field opens blank. **Enter** saves the entry, **F2** edits an existing one, and **Delete** removes it after confirmation.

On a compact Mac keyboard, **Control+I** opens Add from either the Characters or Recurring search field or list. **Backspace** (labeled **Delete** on many Macs) removes the selected entry from a list of names, bookmarks, or dictionary words. In a text field it deletes the preceding character.

The right panel works the same way. **Ctrl+Shift+3** searches **Visit history**, and **Ctrl+Shift+4** searches **Genres** or **Titles**. Choose a visit or title to go to its passage. In **Genres**, press **Enter** to write the next crumb in the highlighted genre, or **Ctrl+Enter** to see every mention of that genre in the document.

In a sidebar, Bookmarks, or Insert Symbol, a filled search field shows a **Clear Search** button. From the keyboard, select all (**Ctrl+A**, or **Command+A** on a Mac) and press **Backspace** to clear the field and keep focus there.

Each group of names occupies one line in the document’s `.characters` or `.recurring` companion file. The first name sets the alphabetical order. For example, `"Fox, Captain", Red Fox, Captain Fox` gives one character three names. Use double quotes around a name that contains a comma. In Add or Edit, **Exclude from autocomplete** turns off automatic and on-demand **F5** suggestions for that entry. You can still find, underline, and insert its names, and spell check continues to accept them. That preference travels with the list.

When just one name fits what you’ve typed, the suggested ending appears in the writing area. By default it appears after three characters, at 30% of the normal text color against the paragraph background. For example, type `Inspector Goo` and press **F5** to complete `Inspector Goose`. When several names fit, **F5** shows a list. Choose one with the arrows and **Enter**, or dismiss the list with **Escape**. **Settings → Terms** controls completion for each list independently (**Automatic**, **On demand**, or **Off**). You can change the minimum number of characters and the underline color. Each list also has its own underline setting (**All mentions**, **Current group only**, or **Off**).

Put the cursor on or immediately after a name. **F6** finds the previous mention under any name in the same entry. **Shift+F6** finds the next. When a name belongs to several entries, you can choose which one to follow. **Ctrl+Shift+J** or **Ctrl+click** follows a numbered reference such as `Cranolo 200` in Crumb mode, or goes to the previous mention of a name in either mode. **Ctrl+Shift+click** goes forward. On a Mac, **Command+click** and **Command+Shift+click** also work. Jumps stop at the first or last mention. **Alt+Left** or **F2** returns you to where you were writing, even if you clicked a word several lines away. **Alt+Right** or **Shift+F2** moves forward again.

Names match regardless of capitalization or the use of curly or straight apostrophes. A longer name covers a shorter name inside the same mention. If you’ve listed both `Inspector Goose` and `Goose`, “Inspector Goose saluted a goose” has two matches. The results, underlines, and navigation all follow this rule. Each result shows the matched text in bold in its surrounding passage. Hover over any column in an **Occurrences** row to read its whole paragraph or crumb. The hint wraps to about 70 characters per line and bolds every match for the selected term, including its other names. For a very long paragraph, move the pointer into the hint and scroll to read the rest. In Crumb mode you can follow or find a genre such as *Night Audit* anywhere it appears. Genres use the underline setting for **Recurring** and stay out of autocomplete.

American English spell check uses the Hunspell en_US dictionary and is on by default. Press **Ctrl+.** on a misspelled word, select a suggestion with the arrow keys and press **Enter** to replace that occurrence, or **Escape** to leave it alone. In Generic mode it checks all ordinary prose, even a line that looks like a numbered crumb header. Press **F8** to review a possible mistake. Choose a suggestion, replace one or all occurrences, ignore the word once or throughout the document, or add it to the dictionary. **Ctrl+Shift+D** opens **Manuscript Dictionary** for the current document. Its `.dictionary` companion file holds one word per line, and capitalization doesn’t affect matching.

Spell check accepts complete names in **Characters** and **Recurring**, as well as complete genre names in Crumb mode. To recognize a shorter name on its own, add it as another name in the entry. Straight and curly apostrophes both work in contractions such as `I’m`. Adding `Hedberg` also accepts `Hedberg’s` and `Hedberg's`. Web addresses are skipped. Use **Ctrl+,** to open Settings and switch spell check on or off.

### Links, word selection, and dictionaries

Web addresses appear underlined. **Ctrl+click** opens a link in your browser (**Command+click** also works on a Mac). With the cursor on the address, press **Ctrl+Shift+J**, or choose **Open Link** from the writing area’s context menu. An address starting with `www.` opens using HTTPS. A sentence-ending comma or period stays in the prose. A closing parenthesis that belongs to the address stays with the link.

Double-click or press **Ctrl+2** to select a word. In `notwithstanding—not`, either word can be selected separately, and clicking the em dash selects the dash itself. Internal punctuation stays with words such as `O’Brien` and `well-read`.

Press **F7** to look up the selection or the word at the cursor in the offline English thesaurus. Scroll through the alternatives by meaning, choose one with the arrow keys, and press **Enter** to replace the original wording in one undo step. **Ctrl+C** copies the alternative, **Ctrl+L** looks up another word, and **Escape** closes the window. For a word such as `doctor`, choose the meaning you intend before picking an alternative.

For Merriam-Webster in your browser, select a phrase or put the cursor on a word. Press **Ctrl+Shift+L**, release the keys, then press **D** for the dictionary, **S** for the entry’s synonyms section, or **T** for the thesaurus. The status bar shows the three choices until you choose one or press **Escape**. You can also choose the destination under **Tools → Look Up in Merriam-Webster**. Only these web lookups send the word or phrase to the website.

## Statistics and daily count

**Ctrl+Shift+I** opens **Manuscript Statistics**. It shows the number of crumbs or nonblank paragraphs, the total word count, and the average words per crumb or paragraph to two decimal places. **Ctrl+C** copies all three figures with their labels and your usual thousands separators.

In Crumb mode the daily counter tracks how many of today’s new crumbs remain. In Generic mode it shows the net change in words. Crumb Writer remembers each document’s counts on this computer between sessions. A new local date starts a new count. To set a starting figure, open **Tools → Set Today’s Count**, enter the value, and press **Enter**. **Reset to Zero** fills in zero for you to confirm. Generic mode accepts negative numbers. Further edits, including Undo, count from the figure you set.

## Bookmarks and saves

Live saving starts enabled at **300 seconds**. In **Tools → Settings → Writing**, enter **3600** for one hour or **7200** for two hours. The field accepts whole seconds from 1 through 2,147,483,647. The interval counts from the first unsaved edit, including while you continue typing. **Ctrl+S** saves immediately. **Copy deleted text to the clipboard** starts off. Explicit Cut still copies.

**Ctrl+Shift+B** bookmarks the current line. Choose a category and give the bookmark a name, or press **Enter** to use the next number in the last category. **Alt+B** (**Ctrl+Shift+F7** on macOS) opens your bookmarks as a searchable tree or list. Each one shows its line number and crumb title or the start of its paragraph. A category with one bookmark opens that bookmark directly. Insert a paragraph above a bookmarked line 200 and the bookmark moves to 201. Delete the bookmarked line and it points to the following line. At the end of the file it moves to the last remaining line, or line 1 in an empty document. Undo and Redo move bookmarks with the edit. To move one deliberately, place the manuscript caret at its new paragraph or crumb, open Bookmarks, select the bookmark, and choose **Move**. Its name and category stay the same. Hover over any button for an explanation.

For `Harbor.txt`, bookmarks live in `Harbor.txt.bookmarks` in the same folder. Older bookmarks open at their recorded line numbers, up to the end of the document. Newer bookmarks also record clues from the surrounding text, so the editor can find a passage even after you edit it in another program. If the passage and its neighbors have disappeared, the editor uses the nearest valid line to the saved number. **Save As** carries the bookmarks, the Characters and Recurring lists, and the manuscript dictionary to the new filename. Your writing and spacing preferences apply to both copies.

**Compare with Startup Backup** opens a read-only view of the paragraphs that have changed since this file was opened. The backup appears on the left and your current text on the right. Use **F3** and **Shift+F3** to move through changes, **F5** to compare again after editing, or **Escape** to close the comparison.

By default, Crumb Writer makes a dated backup beside the document before you start editing and saves in the background while you write. When closing with unsaved changes, choose **Save and Close**, **Discard Unsaved Changes**, or **Keep Editing**. With session restoration enabled, **Save and Restore Tabs** also keeps untitled work for your next launch. **Save and Close** waits until your latest edit reaches disk. If saving fails, the window stays open.

[BETTER_AGENTS.md](BETTER_AGENTS.md) documents the file format, counting rules, keyboard controls, backup and recovery behavior, code structure, and maintenance checks.

## Nerd Section

This reference covers the manuscript on disk, platform dependencies, source builds, verification, and licenses. The complete format reference is available in **Help → Pretty Text Format Specification**. The maintenance guide contains the implementation history, decisions, file map, and detailed test procedures. [Pretty Text format specification](docs/Pretty-Text-Format.txt) · [Maintenance guide](BETTER_AGENTS.md)

### Source and testing

The C core detects Crumb manuscripts and handles file text and word counts. The Qt 6 Widgets application implements the editor, menus, manuscript tabs, panels and dialogs. Its Pretty Text parser is shared by the writing view and document conversion. Each manuscript session owns its editing and saving state. The original UTF-8 manuscript, its optional metadata companions, and the general application settings have separate lifetimes.

The `v4.0` tag identifies the source used for the published installers. The `main` branch includes the current user guide. The supported build entry points are the BSD-compatible Makefile and CMake. `CMakeLists.txt` lists the Qt modules and library requirements. `data/crumbwriter.qrc` embeds this guide and the canonical Pretty Text reference so both can be read offline. `packaging/` contains the platform recipes and third-party notice inventory.

Run `make check` with a Qt display and the English dictionaries installed. The suites cover the C parser, document storage, Qt editing and navigation, native commands, manuscript conversion and the reference displayed by Help. Use `crumbwriter --version` for the application version and `crumbwriter --smoke-test` for a short installed-program check in a graphical session. The maintenance guide also explains the large-manuscript typing benchmark. [Maintenance guide](BETTER_AGENTS.md)

### Runtime dependencies and platform support

Crumb Writer uses Qt 6. On FreeBSD and Linux you can run it on a desktop such as GNOME or Xfce, under a standalone X11 window manager, or with a Wayland compositor.

Choose the FreeBSD package for your major version. Its Qt libraries must be available from your configured package repository. Each Ubuntu LTS package covers its release series, including point updates. Debian 13 has its own package built against Debian’s libraries. On other Ubuntu and Debian versions, compatibility depends on the available Qt, Hunspell, and GLib versions. You can also build from source on other Linux distributions that provide those development packages.

On Windows 11 on Arm, the installer runs the x64 build through Windows emulation. The Windows and Mac downloads include Qt, American English spelling, and the offline thesaurus. On FreeBSD, Ubuntu, and Debian, the package manager installs them.

### Plain text file format

Crumb Writer saves documents in both modes as **UTF-8 without a byte order mark (BOM)**. UTF-8 keeps accents, curly quotes, and symbols such as ♫ in the text itself. If you open a UTF-8 file that begins with a BOM, the editor omits that mark the next time it writes the file. The startup backup preserves the original bytes, including any BOM.

One file line holds a paragraph in Generic mode or a piece in Crumb mode. Pretty Text tables store their rows, borders, and padding on separate physical lines. Ordinary prose wraps to the width of the writing area on screen. Resizing the window never inserts line breaks into the file. Deliberate blank lines survive wherever you put them, including before the first paragraph and after the last. A final line ending is optional. Saving preserves existing line endings where possible, and an empty document saves as an empty file.

The first line determines the mode. A `//` outside a web address switches the editor to Crumb mode. All other first lines, including a blank line or `https://www.thecrumbs.org/`, select Generic mode. To open an older collection that begins with `Crumb 1:` in Crumb mode, insert the collection title and `//` before that first header. The mode updates as you edit and appears at the right end of the status bar.

### Reproducing word counts

To reproduce the count yourself on FreeBSD, Linux, or macOS, run the command below. On line 1, `sed` replaces the first literal `//` with a space. On every line, it replaces each em dash and each nonoverlapping ` / ` with a space. Then `wc -w` counts the words. For the first crumb alone, remove the collection title and its `//` separator before applying the last two substitutions to that line.

~~~sh
sed -e '1s@//@ @' -e 's/—/ /g' -e 's@ / @ @g' Crumbs.txt | wc -w
~~~

The exact count for unusual Unicode characters depends on the platform’s `wc -w`. FreeBSD and macOS check the remaining UTF-8 bytes individually. On Ubuntu, GNU `wc` reads whole characters in a UTF-8 locale. The Windows build reproduces FreeBSD 15.x’s `C.UTF-8` result, independent of the Windows display language. [FreeBSD implementation](https://github.com/freebsd/freebsd-src/blob/releng/15.0/usr.bin/wc/wc.c) · [Apple implementation](https://github.com/apple-oss-distributions/text_cmds/blob/main/wc/wc.c) · [GNU word counting](https://www.gnu.org/software/coreutils/manual/html_node/wc-invocation.html)

### Build and run on FreeBSD

Choose the instructions for a first [source installation](#first-installation) or for an [update](#update) of an existing checkout.

#### First installation

For a source installation on FreeBSD 14.x or 15.x, install the dependencies as root.

~~~sh
pkg install git pkgconf glib qt6-base hunspell en-hunspell en-mythes poppler-utils
~~~

Clone the source as your desktop account.

~~~sh
git clone --branch main https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
~~~

From that checkout, run the following command as root. It builds the application and installs the executable, desktop launcher, icons, manual, and license under `/usr/local`.

~~~sh
make install
~~~

Open the desktop application launcher, type **Crumb Writer**, and press **Enter**. **Ctrl+O** opens a document with the cursor at the end. By default, the editor restores your open windows and tabs at startup. **F1** opens the searchable keyboard guide.

For a personal installation, run `make install PREFIX="$HOME/.local"` as your desktop account. That account’s graphical session needs `$HOME/.local/bin` on its `PATH` so the launcher can find the executable.

#### Update

When updating a source build from 2.5.1 or earlier, install the thesaurus data as root with `pkg install en-mythes`. Save your writing and close Crumb Writer. Update the existing checkout as your desktop account.

~~~sh
cd crumbwriter
git pull --ff-only
~~~

In the updated directory, repeat the original installation command and prefix. For a system installation, run `make install` as root. Reopen **Crumb Writer** from the application menu. **Help → About Crumb Writer** opens About, which shows the installed version.

### Build and run on OpenBSD

OpenBSD 8.0 can build either the [version 4 source](#build-the-version-4-source) or the [published 4.0 port](#build-the-published-40-port).

#### Build the version 4 source

On OpenBSD 8.0, install the base and X sets and the build dependencies. Run this command as root.

~~~sh
pkg_add git cmake-core ninja qt6-qtbase glib2 libarchive hunspell poppler-utils python3
~~~

As your desktop account, build the executable and fetch the pinned English dictionaries and their original notices.

~~~sh
git clone --branch main https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
cmake -S . -B build -G Ninja -DBUILD_TESTING=OFF -DQt6_DIR="$(pkg_info -L qt6-qtbase | sed -n 's|/Qt6Config\.cmake$||p')"
cmake --build build
python3 packaging/shared/stage.py --destination "$PWD/build/word-data"
~~~

In the same checkout, install the application and its word data as root.

~~~sh
cmake --install build --prefix /usr/local
install -d /usr/local/share/crumbwriter /usr/local/share/doc/crumbwriter/third-party
cp -R build/word-data/dictionaries build/word-data/thesaurus /usr/local/share/crumbwriter/
cp -R build/word-data/third-party/MyThes build/word-data/third-party/SCOWL /usr/local/share/doc/crumbwriter/third-party/
~~~

Launch `crumbwriter` in your desktop session. Run `crumbwriter --smoke-test` to check the installed program, dictionaries, and PDF tools.

#### Build the published 4.0 port

The published OpenBSD 8.0 amd64 package uses the ports infrastructure. Install the base and X sets and use the **8.0 release** ports tree. The tree belongs in `/usr/ports`. With a fresh tree, run the following as root.

~~~sh
cd /tmp
ftp -o ports.tar.gz https://cdn.openbsd.org/pub/OpenBSD/8.0/ports.tar.gz
ftp -o SHA256.sig https://cdn.openbsd.org/pub/OpenBSD/8.0/SHA256.sig
signify -C -p /etc/signify/openbsd-80-base.pub -x SHA256.sig ports.tar.gz
tar -xzf ports.tar.gz -C /usr
PKG_PATH=https://cdn.openbsd.org/pub/OpenBSD/8.0/packages/amd64/ pkg_add git cmake-core ninja qt6-qtbase glib2 libarchive hunspell poppler-utils desktop-file-utils gtk4-update-icon-cache xz
~~~

The command uses the signed packages built for the release ports tree. On a machine already using updated stable libraries, use its matching OpenBSD 8.0 stable ports tree (CVS tag OPENBSD_8_0). Clone the matching Crumb Writer release as your desktop account. From the checkout, run the remaining commands as root to install the port under `mystuff`, compile the editor and install the resulting package. The port fetches the versioned source archive, checks its digest and installs the spelling and thesaurus data.

~~~sh
git clone --branch v4.0 https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
mkdir -p /usr/ports/mystuff/editors/crumbwriter
cp -R packaging/openbsd/port/. /usr/ports/mystuff/editors/crumbwriter/
cd /usr/ports/mystuff/editors/crumbwriter
make install
~~~

Run `crumbwriter --smoke-test` in your desktop session to check the installed editor, spelling, thesaurus and file handling. [OpenBSD ports guide](https://www.openbsd.org/faq/ports/ports.html)

### Build and run on Ubuntu

The release includes native Ubuntu 24.04 LTS, Ubuntu 26.04 LTS, and Debian 13 packages. From a terminal on the desktop account, install the build tools, Qt 6, GLib, Hunspell, and the American English spelling and thesaurus dictionaries, then build and install the desktop application.

~~~sh
sudo apt update
sudo apt install git build-essential pkgconf qt6-base-dev qt6-wayland libglib2.0-dev libhunspell-dev libarchive-dev poppler-utils hunspell-en-us mythes-en-us libxcb-cursor0
git clone --branch main https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
sudo make install
~~~

Open the desktop application menu, search for **Crumb Writer**, and press **Enter**. For a source update from 2.5.1 or earlier, first run `sudo apt install mythes-en-us`. For subsequent updates, close the application, run `git pull --ff-only` in the checkout, and run `sudo make install` again. On either platform, `make` as your desktop account can perform the compilation ahead of the system installation. Run `make check` in a graphical session for the parser, storage, and editor tests. [Unix package, desktop, and tiling checks](https://github.com/AlfredoLlaquet/crumbwriter/actions/workflows/check.yml)

### Verify a download

GitHub Actions creates a signed build record, called an **artifact attestation**, for each published release package and its checksum list. With GitHub CLI installed and signed in, run the command for the file just downloaded, in the folder containing it.

~~~text
gh attestation verify crumbwriter-4.0_3-FreeBSD-15-amd64.pkg --repo AlfredoLlaquet/crumbwriter
gh attestation verify crumbwriter-4.0-FreeBSD-14-amd64.pkg --repo AlfredoLlaquet/crumbwriter
gh attestation verify crumbwriter-4.0.tgz --repo AlfredoLlaquet/crumbwriter
gh attestation verify crumbwriter_4.0-ubuntu26.04_amd64.deb --repo AlfredoLlaquet/crumbwriter
gh attestation verify crumbwriter_4.0-debian13_amd64.deb --repo AlfredoLlaquet/crumbwriter
gh attestation verify crumbwriter_4.0-ubuntu24.04_amd64.deb --repo AlfredoLlaquet/crumbwriter
gh attestation verify CrumbWriter-4.0-Windows-x64-Setup.exe --repo AlfredoLlaquet/crumbwriter
gh attestation verify CrumbWriter-4.0-macOS-Universal.dmg --repo AlfredoLlaquet/crumbwriter
~~~

A successful check identifies the repository, build workflow, and source revision that produced the downloaded bytes. Windows SmartScreen and Apple Gatekeeper make their own decisions when opening the program. [GitHub CLI verification guide](https://cli.github.com/manual/gh_attestation_verify)

For a quick integrity check, download the checksum list for the same release and compare the 64 hexadecimal characters beside your filename with your local result. On FreeBSD, run `sha256 -q crumbwriter-4.0_3-FreeBSD-15-amd64.pkg`. On Ubuntu, run `sha256sum crumbwriter_4.0-ubuntu24.04_amd64.deb`. On macOS, run `shasum -a 256 CrumbWriter-4.0-macOS-Universal.dmg`. In Windows PowerShell, use `Get-FileHash .\CrumbWriter-4.0-Windows-x64-Setup.exe -Algorithm SHA256`. [Version 4.0 checksums](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.0/SHA256SUMS)

The repository uses GitHub’s **immutable releases**. When a release is published with this setting, GitHub locks the tag to its source commit and locks the attached files. The signed build record independently lets a reader verify the downloaded bytes. [GitHub’s immutable release guide](https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases)

### License and warranty

Crumb Writer’s original code, documentation, and Pretty Text format reference are dedicated to the public domain under the Unlicense. Anyone may use, copy, modify, sell, or redistribute it. The software is provided “as is,” without warranty. To the fullest extent permitted by applicable law, the authors disclaim liability for claims or damages arising from its use. The BSD first badge has a separate CC0 dedication, included with the app. You retain your rights to your writing. [Full text of the Unlicense](LICENSE)

The bundled libraries, spelling dictionary, and WordNet thesaurus data have their own licenses. The Windows installation folder and the Mac app’s `Contents/Resources` folder contain `third-party/README.txt` and the individual notices. Corresponding library sources and build recipes are available alongside the installers on each release page. Inside the editor, **About Crumb Writer → View License** opens the full Crumb Writer license offline.

### Licenses and credits

**Help → Licenses** opens the project license, artwork and data notices, and the component inventory offline. The FreeBSD 15 test package ships the unmodified MyThes reader, the Unicode-derived symbol catalog, and the BSD first artwork with their notices. The FreeBSD package manager supplies Qt, GLib, Hunspell, the English spelling dictionary and thesaurus data, and the PDF extraction tool separately. The installed documentation is in `/usr/local/share/doc/crumbwriter`. The OpenBSD packaging recipe also includes notices for its bundled word data. The published Windows and macOS installers include notices for the libraries and tools they distribute. Matching source archives and build recipes accompany those installers. [Third-party notices](NOTICE.md) · [Release downloads](https://github.com/AlfredoLlaquet/crumbwriter/releases)

<br>

### Alfredo Llaquet-Alsina is not only a BSD enthusiast, but also a writer. Please visit [www.TheCrumbs.org](https://www.thecrumbs.org/) and take a look at his work, free for everyone.

<br>
