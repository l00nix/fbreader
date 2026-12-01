# fbreader for ELKS

The first component is a standalone FB2-to-HTML converter for reading books offline in ELKSWeb or WebNX. It runs outside both browser executables.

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

A separate ELKS executable that opens a local FB2 directly is a later experiment.
Start with a streaming XML reader and a byte limit per generated HTML page.
Measure executable size and peak conventional memory on the PPC before deciding
whether it should launch WebNX or reuse the renderer in its own executable.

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
