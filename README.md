# fbreader for ELKS

The native front end opens local FictionBook files offline using the existing
ELKSWeb or WebNX viewer. A Python converter is also available for preparing
books on a modern machine.

## Native reader

Build with the ELKS IA-16 cross compiler on PATH.

```sh
make -C native
```

Copy `native/fbreader` to ELKS and make it executable. Start a Nano-X server
before opening a book in WebNX.

```sh
fbreader /book/alice.fb2
fbreader --direct /book/alice.fb2
```

The default opens WebNX. `--direct` opens direct-console ELKSWeb instead.
The reader accepts an uncompressed UTF-8 FB2 file. It streams the first
body into bounded HTML files under a new `/tmp/fbr*` directory, then
replaces its own process with the existing browser. No separate conversion
command or network setup is needed. It converts the whole main body before
opening the first page. The temporary HTML remains available for navigation
and re-opening. After closing the browser, you can delete the specific
directory printed at launch.

Each page has a number and navigation links. Scroll to the bottom of the page
for **Next**. `--convert-only` prints the first generated page path without
starting the browser. `--measure` runs ELKS `meminfo` before closing the
input and output files. The reader handles paragraphs, headings and verse
with basic ASCII output. It skips illustrations and secondary bodies and
supports the standard XML entities and numeric references. DTDs, CDATA,
complex XML and faithful Unicode rendering are outside this prototype.

## Host converter

Run the converter on a modern machine with Python 3. It uses the standard library.

```sh
python3 fb2tohtml.py book.fb2 book-html
```

Copy the generated directory to ELKS and open its first page in an existing Nano-X session.

```sh
webnx /book/p000001.htm
```

The converter packs headings and paragraphs from the first FictionBook body into linked HTML files. The names fit DOS 8.3. Page numbers and Previous, Next and Start links are available above and below the text. The default cap is 4,096 bytes per file. Use `--page-bytes` to choose a cap from 1,024 to 8,192 bytes. This limits input file size. WebNX will also use RAM for parsing, layout and its display.

This prototype handles uncompressed text-first FB2. It flattens inline styles, leaves out pictures and secondary bodies such as notes, and simplifies text to ASCII for ELKS fonts. Characters without an ASCII equivalent become question marks. Books that depend on non-Latin scripts need an encoding and font pass before this workflow is suitable for them.

The sample FB2 fixture in `examples/alice-ch1.fb2` wraps Chapter I of Lewis Carroll's *Alice's Adventures in Wonderland* in FictionBook markup. The text comes from [Project Gutenberg ebook #11, mirrored by GITenberg](https://github.com/GITenberg/Alice-s-Adventures-in-Wonderland_11/blob/master/11-0.txt). For a quick check, run `python3 fb2tohtml.py examples/alice-ch1.fb2 book-html`. Only the generated HTML travels to the ELKS machine.

## Development

Run `python3 -m unittest discover -s tests` from the repository root.

The native build has a separate executable and adds no bytes to either browser.
The host and native converters share a sample book and target the same basic
HTML features.

## First PPC check

The four generated chapter pages total 13,554 bytes. The largest is 3,963 bytes.
On the Amstrad PPC 512 with ATI EGA, the allocator fix and 64 KiB of UMB, a
WebNX benchmark build loaded and drew the first page from disk in about 24
seconds, with 144 KiB of ELKS main memory free. FTP and Telnet were paused
while the page was open. The benchmark exited cleanly and returned to its
starting free memory.

The EGA capture had vertical striping. A read-only check confirmed that
PicoMEM was still mapping SRAM over the graphics aperture, so this run
measures loading and memory headroom. Next/Previous navigation was verified
with the earlier prototype in QEMU.

## Native PPC check

The 8086 executable is 9,472 bytes. During conversion of the bundled
chapter on the PPC, ELKS reported 8,608 bytes of code and 8,016 bytes of data
for fbreader (16,624 bytes in total), sampled with both files open.
The four generated pages occupied 12,475 bytes, with a largest page of
3,733 bytes.

After handoff, fbreader was absent from the memory map and 149 KiB of main
memory remained free with stock WebNX 0.7 and the EGA Nano-X server running.
The test used 64 KiB of UMB and kept ktcp running while pausing FTP and
Telnet. Free main memory returned to 413 KiB after teardown, before those
daemons restarted.

The same native executable opened the raw FB2 in ELKS under QEMU, where Next
and Previous were checked visually. The physical EGA capture still showed
striping with the current PicoMEM video mapping. The direct ELKSWeb launch
option has not been exercised on the PPC.
