import os
from pathlib import Path
import shlex
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest


ROOT = Path(__file__).resolve().parents[1]


class NativeReaderTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.scratch = TemporaryDirectory()
        cls.addClassCleanup(cls.scratch.cleanup)
        cls.binary = Path(cls.scratch.name) / 'fbreader'
        subprocess.run(shlex.split(os.environ.get('CC', 'cc')) + [
            '-std=c99', '-Wall', '-Wextra', '-Werror',
            str(ROOT / 'native/fbreader.c'), '-o', str(cls.binary),
        ], check=True)

    def read_book(self, source):
        result = subprocess.run([self.binary, '--convert-only', source],
                                check=True, capture_output=True, text=True)
        first = Path(result.stdout.strip())
        self.addCleanup(shutil.rmtree, first.parent)
        return sorted(first.parent.glob('*.htm'))

    def test_book_links_resolve_and_pages_fit(self):
        pages = self.read_book(ROOT / 'examples/alice-ch1.fb2')
        self.assertGreater(len(pages), 1)
        contents = []
        for index, path in enumerate(pages):
            self.assertLessEqual(path.stat().st_size, 4096)
            html = path.read_text(encoding='ascii')
            self.assertIn(f'Page {index + 1}', html)
            if index:
                self.assertIn(f'href="{pages[index - 1].name}">Previous', html)
            if index + 1 < len(pages):
                self.assertIn(f'href="{pages[index + 1].name}">Next', html)
            else:
                self.assertNotIn('>Next</a>', html)
            contents.append(html)
        self.assertIn('Down the Rabbit-Hole', contents[0])

    def test_text_is_escaped_and_notes_are_skipped(self):
        with TemporaryDirectory() as directory:
            fixture = Path(directory) / 'book.fb2'
            fixture.write_text(
                '<?xml version="1.0"?><fb:FictionBook xmlns:fb="urn:test">'
                '<fb:body><fb:section><!-- ignored --><fb:p>A<fb:emphasis>li'
                '</fb:emphasis>ce &lt; &#38; &gt;</fb:p></fb:section></fb:body>'
                '<fb:body><fb:section><fb:p>Secondary body</fb:p></fb:section>'
                '</fb:body></fb:FictionBook>')
            html = self.read_book(fixture)[0].read_text()
            self.assertIn('Alice &lt; &amp; &gt;', html)
            self.assertNotIn('Secondary body', html)

    def test_invalid_document_is_rejected(self):
        with TemporaryDirectory() as directory:
            fixture = Path(directory) / 'book.fb2'
            fixture.write_text('<FictionBook><body><section><p>Text</body></FictionBook>')
            result = subprocess.run([self.binary, '--convert-only', fixture],
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, '')

    def test_missing_viewer_reports_install_command_and_keeps_pages(self):
        for options, viewer in (([], '/bin/webnx'), (['--direct'], '/bin/web')):
            with self.subTest(viewer=viewer):
                if Path(viewer).exists() or (options and Path("/bin/elksweb").exists()):
                    self.skipTest(f'{viewer} is installed on the test host')
                result = subprocess.run(
                    [self.binary, *options, ROOT / 'examples/alice-ch1.fb2'],
                    capture_output=True, text=True)
                saved = next(line for line in result.stderr.splitlines()
                             if line.startswith('Book saved in '))
                pages = Path(saved.removeprefix('Book saved in '))
                self.addCleanup(shutil.rmtree, pages)
                self.assertEqual(result.returncode, 1)
                self.assertIn(f'{viewer} is missing. Run: ept install elksweb',
                              result.stderr)
                self.assertTrue((pages / 'p0001.htm').is_file())


if __name__ == '__main__':
    unittest.main()
