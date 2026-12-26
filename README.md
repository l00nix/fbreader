> ⚠️ I’m developing this project with AI assistance out of personal interest. It may not fully align with the ELKS maintainer team’s architectural or development guidelines. Please use it at your own discretion. ⚠️

# ELKS fbreader

**Development preview.**

The native front end opens local FictionBook files offline using the existing
[ELKSWeb or WebNX](https://github.com/l00nix/ELKSWeb) viewer. A Python converter is also available for preparing
books on a modern machine.

## Install with EPT

With networking running and `REPO=http://ept.8088retro.com` in
`/etc/ept.cfg`, install the browser from general and the reader from nightly.

```sh
ept update
ept install elksweb
ept install -n fbreader
```

The reader package installs `/bin/fbreader` and
`/lib/fbreader/alice.fb2`. If ELKSWeb and WebNX are already installed, skip
the browser installation. Use the direct renderer or start the reader from an
existing Nano-X session. If the selected browser is missing, fbreader prints
the installation command after saving the converted pages.

```sh
fbreader --direct /lib/fbreader/alice.fb2
fbreader /lib/fbreader/alice.fb2
```

Reading local books works offline after installation. The original EPT
catalogue uses `REPO=http://ept-repo.com`. Availability there depends on
acceptance of the upstream recipe and its next nightly build.

## Screenshots

These captures show the native reader opening the bundled raw FB2 in WebNX
under ELKS/QEMU. **Next** on page 1 opens the second page.

![Page 1 in WebNX](docs/screenshots/alice-page-1.png)

![Page 2 in WebNX](docs/screenshots/alice-page-2.png)

## Build from source locally or on a build server

Use a prepared [ELKS](https://github.com/ghaerr/elks) tree with its IA-16
compiler and ELKS libc built. On a Linux build host or via SSH, clone this
repository and point the same build command used by the
[EPT](https://github.com/sammothxc/ept) recipe at that tree.

```sh
git clone https://github.com/l00nix/fbreader.git
cd fbreader
ELKS=/path/to/prepared/elks sh toolchain/build-external.sh
```

The output is `native/fbreader`, an 8086 ELKS executable. If the toolchain
is already on PATH, `make -C native` works as well. The build also works
from a source archive without Git metadata.

Copy `native/fbreader` to ELKS and make it executable. Start a Nano-X server
before opening a book in WebNX.

```sh
fbreader /book/alice.fb2
fbreader --direct /book/alice.fb2
```

The default opens WebNX (`webnx`). `--direct` opens the direct-console browser (`web` with ELKSWeb 0.7.5dev7 or later, or `elksweb` with the current 0.7 stable release).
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

### Convert on ELKS and keep the pages under `/lib`

You can also copy the raw `.fb2` to ELKS and convert it there with the native
`fbreader`. With the EPT package installed, try the bundled book:

```sh
fbreader --convert-only /lib/fbreader/alice.fb2
```

The command prints the first page path, for example
`/tmp/fbr144.0/p0001.htm`. As root, copy **all** the pages to a new directory
under `/lib/fbreader`, replacing `/tmp/fbr144.0` with the directory printed
by your run. Keeping the files together preserves their relative links.

```sh
mkdir /lib/fbreader/alice
cp /tmp/fbr144.0/*.htm /lib/fbreader/alice/
```

To read the saved copy later, open `/lib/fbreader/alice/p0001.htm` in ELKSWeb
or WebNX. With Nano-X running:

```sh
webnx /lib/fbreader/alice/p0001.htm
```

## Development

Run `python3 -m unittest discover -s tests` from the repository root.

The native build has a separate executable and adds no bytes to either browser.
The host and native converters share a sample book and target the same basic
HTML features.

## License

The original fbreader code is licensed under GPL-2.0-or-later. See [LICENSE](LICENSE).
The sample chapter retains its Project Gutenberg attribution above.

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

The PPC-tested 8086 executable was 9,472 bytes. During conversion of the bundled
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
