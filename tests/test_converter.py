from html.parser import HTMLParser
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from fb2tohtml import convert


class Page(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.links = []
        self.content = []
        self.feed(path.read_text(encoding='ascii'))

    def handle_starttag(self, tag, attrs):
        if tag == 'a':
            self.links.append(dict(attrs)['href'])

    def handle_data(self, data):
        self.content.append(data)


class ConverterTest(unittest.TestCase):
    def test_chapter_navigation_and_page_numbers(self):
        sample = Path(__file__).resolve().parents[1] / 'examples/alice-ch1.fb2'
        with TemporaryDirectory() as directory:
            output = Path(directory) / 'book'
            count = convert(sample, output, 4096)
            pages = sorted(output.glob('*.htm'))
            self.assertEqual(count, len(pages))
            self.assertGreater(count, 1)
            for i, path in enumerate(pages):
                page = Page(path)
                self.assertLessEqual(path.stat().st_size, 4096)
                self.assertIn(f'Page {i + 1} of {count} | ', page.content)
                self.assertIn(pages[0].name, page.links)
                if i:
                    self.assertIn(pages[i - 1].name, page.links)
                if i + 1 < count:
                    self.assertIn(pages[i + 1].name, page.links)
                self.assertTrue(all((output / link).is_file() for link in page.links))

    def test_long_escaped_paragraph_is_bounded_and_preserved(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / 'long.fb2'
            source.write_text('<FictionBook><body><section><p>' + '&amp;' * 2000
                              + '</p></section></body></FictionBook>')
            output = root / 'book'
            self.assertGreater(convert(source, output, 1024), 1)
            text = []
            for path in sorted(output.glob('*.htm')):
                self.assertLessEqual(path.stat().st_size, 1024)
                text.extend(Page(path).content)
            self.assertEqual(''.join(text).count('&'), 2000)


if __name__ == '__main__':
    unittest.main()
