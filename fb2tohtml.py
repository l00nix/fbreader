#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Convert an uncompressed FictionBook file to small, linked HTML pages."""
import argparse
import html
from pathlib import Path
import textwrap
import unicodedata
import xml.etree.ElementTree as ET

PUNCTUATION = str.maketrans({
    '‘': "'", '’': "'", '“': '"', '”': '"', '—': '--', '–': '-',
    '…': '...', ' ': ' ',
})


def plain(value):
    value = unicodedata.normalize('NFKD', value.translate(PUNCTUATION))
    return ' '.join(''.join(c for c in value if not unicodedata.combining(c))
                    .encode('ascii', 'replace').decode('ascii').split())


def blocks(node):
    tags = {'title': 'h2', 'subtitle': 'h3', 'p': 'p', 'v': 'p',
            'text-author': 'p'}
    for child in node:
        if child.tag in tags:
            content = plain(''.join(child.itertext()))
            if content:
                yield tags[child.tag], content
        elif child.tag in {'section', 'epigraph', 'cite', 'poem', 'stanza'}:
            yield from blocks(child)


def name(number):
    return f'p{number:06}.htm'


def document(title, items, number, last):
    nav = []
    if number > 1:
        nav.append(f'<a href="{name(number - 1)}">Previous</a>')
    if number < last:
        nav.append(f'<a href="{name(number + 1)}">Next</a>')
    nav.append(f'<a href="{name(1)}">Start</a>')
    links = f'Page {number} of {last} | ' + ' | '.join(nav)
    return (f'<!DOCTYPE html>\n<html><head><title>{title} - {number}</title></head>'
            f'<body><p>{links}</p>\n<h1>{title}</h1>\n'
            + ''.join(items) + f'<hr><p>{links}</p></body></html>\n')


def convert(source, destination, page_bytes):
    root = ET.parse(source).getroot()
    for node in root.iter():
        node.tag = node.tag.rsplit('}', 1)[-1]
    body = root.find('body')
    if root.tag != 'FictionBook' or body is None:
        raise ValueError('Expected a FictionBook document with a body')
    title = html.escape(plain(root.findtext('description/title-info/book-title', source.stem))[:100])
    # Reserve space for both navigation bars at their maximum length.
    budget = page_bytes - len(document(title, [], 999998, 999999))
    if budget < 300:
        raise ValueError('Page limit is too small for the book title and navigation')
    pages, current = [], []
    used = 0
    for tag, content in blocks(body):
        # A single character can expand to six bytes after HTML escaping.
        parts = [content] if len(html.escape(content)) + 10 <= budget else textwrap.wrap(
            content, width=(budget - 10) // 6, break_on_hyphens=False)
        for part in parts:
            item = f'<{tag}>{html.escape(part)}</{tag}>\n'
            if used + len(item) > budget:
                pages.append(current)
                current, used = [], 0
            current.append(item)
            used += len(item)
    if not current:
        raise ValueError('The main body has no supported text blocks')
    pages.append(current)
    if len(pages) > 999999:
        raise ValueError('Too many pages')
    destination.mkdir()
    for number, page in enumerate(pages, 1):
        data = document(title, page, number, len(pages)).encode('ascii')
        assert len(data) <= page_bytes
        (destination / name(number)).write_bytes(data)
    return len(pages)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output_directory', type=Path, help='must not exist')
    parser.add_argument('--page-bytes', type=int, default=4096,
                        help='maximum bytes per HTML page (default: 4096)')
    args = parser.parse_args()
    if not 1024 <= args.page_bytes <= 8192:
        parser.error('--page-bytes must be between 1024 and 8192')
    try:
        count = convert(args.source, args.output_directory, args.page_bytes)
    except (OSError, ET.ParseError, ValueError) as exc:
        parser.exit(1, f'{exc}\n')
    print(f'Wrote {count} pages. Open {args.output_directory / name(1)}.')


if __name__ == '__main__':
    main()
