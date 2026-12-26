/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Small offline FB2 reader front end. HTML is rendered by the existing browser. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define PAGE_TEXT 3500
#define MAX_DEPTH 24
#define MAX_TAG 24
#define WORD_BYTES 96

static FILE *input, *output;
static char directory[24], path[40];
static char stack[MAX_DEPTH][MAX_TAG];
static char word[WORD_BYTES];
static unsigned depth, body, block, word_len, used, pages;
static int heading, paragraph, pending_space, failed;

static void emit(const char *s)
{
    if (!failed && fputs(s, output) < 0)
        failed = 1;
}

static void page_path(unsigned n)
{
    sprintf(path, "%s/p%04u.htm", directory, n);
}

static void nav(unsigned n, int next)
{
    char link[100];
    emit("<p>");
    if (n > 1) {
        sprintf(link, "<a href=\"p%04u.htm\">Previous</a> | ", n - 1);
        emit(link);
    }
    if (next) {
        sprintf(link, "<a href=\"p%04u.htm\">Next</a> | ", n + 1);
        emit(link);
    }
    sprintf(link, "<a href=\"p0001.htm\">Start</a> | Page %u", n);
    emit(link);
    emit("</p>\n");
}

static void end_paragraph(void)
{
    if (!paragraph)
        return;
    emit(paragraph == 2 ? "</h2>\n" : "</p>\n");
    used += 6;
    paragraph = 0;
    pending_space = 0;
}

static void end_page(int next)
{
    if (!output)
        return;
    end_paragraph();
    emit("<hr>");
    nav(pages, next);
    emit("</body></html>\n");
    if (fclose(output) != 0)
        failed = 1;
    output = NULL;
}

static int start_page(void)
{
    if (pages >= 9999 || failed)
        return 0;
    page_path(pages + 1);
    output = fopen(path, "w");
    if (!output)
        return 0;
    ++pages;
    used = 0;
    emit("<html><head><title>Book</title></head><body>\n");
    nav(pages, 0);
    return !failed;
}

static const char *escape_char(int ch)
{
    switch (ch) {
    case '&': return "&amp;";
    case '<': return "&lt;";
    case '>': return "&gt;";
    default: return NULL;
    }
}

static void flush_word(void)
{
    unsigned i, size = 0;
    const char *escape;

    if (!word_len || failed)
        return;
    for (i = 0; i < word_len; i++) {
        escape = escape_char(word[i]);
        size += escape ? strlen(escape) : 1;
    }
    if (output && used + size + 16 > PAGE_TEXT)
        end_page(1);
    if (!output && !start_page()) {
        failed = 1;
        return;
    }
    if (!paragraph) {
        paragraph = heading ? 2 : 1;
        emit(heading ? "<h2>" : "<p>");
        used += 4;
    } else if (pending_space) {
        if (fputc(' ', output) == EOF)
            failed = 1;
        used++;
    }
    for (i = 0; i < word_len && !failed; i++) {
        escape = escape_char(word[i]);
        if (escape)
            emit(escape);
        else if (fputc(word[i], output) == EOF)
            failed = 1;
    }
    used += size;
    word_len = 0;
    pending_space = 0;
}

static void text_char(int ch)
{
    if (!block || failed)
        return;
    if (isspace((unsigned char)ch)) {
        flush_word();
        pending_space = 1;
    } else {
        if (word_len == sizeof(word))
            flush_word();
        if (!failed)
            word[word_len++] = (char)ch;
    }
}

/* UTF-8 input. Keep the common punctuation used by English-language books. */
static int ascii_char(unsigned long ch)
{
    if (ch < 128)
        return ch ? (int)ch : '?';
    if (ch == 0xa0)
        return ' ';
    if (ch == 0x2018 || ch == 0x2019)
        return '\'';
    if (ch == 0x201c || ch == 0x201d)
        return '"';
    if (ch == 0x2013 || ch == 0x2014)
        return '-';
    return '?';
}

static int utf_char(int lead)
{
    unsigned count;
    unsigned long value;
    int ch;

    if (lead < 128)
        return lead;
    if (lead >= 0xc2 && lead <= 0xdf) {
        count = 1;
        value = lead & 31;
    } else if (lead >= 0xe0 && lead <= 0xef) {
        count = 2;
        value = lead & 15;
    } else if (lead >= 0xf0 && lead <= 0xf4) {
        count = 3;
        value = lead & 7;
    } else {
        failed = 1;
        return '?';
    }
    while (count--) {
        ch = getc(input);
        if (ch < 0x80 || ch > 0xbf) {
            failed = 1;
            return '?';
        }
        value = (value << 6) | (ch & 63);
    }
    return ascii_char(value);
}

static int entity(void)
{
    char name[15], *end;
    unsigned n = 0;
    unsigned long value;
    int ch;

    while ((ch = getc(input)) != EOF && ch != ';') {
        if (n == sizeof(name) - 1 || ch == '<') {
            failed = 1;
            return '?';
        }
        name[n++] = (char)ch;
    }
    name[n] = 0;
    if (ch == ';') {
        if (!strcmp(name, "amp")) return '&';
        if (!strcmp(name, "lt")) return '<';
        if (!strcmp(name, "gt")) return '>';
        if (!strcmp(name, "apos")) return '\'';
        if (!strcmp(name, "quot")) return '"';
        if (name[0] == '#') {
            const char *digits = name + (name[1] == 'x' ? 2 : 1);
            value = strtoul(digits, &end, name[1] == 'x' ? 16 : 10);
            if (end != digits && !*end)
                return ascii_char(value);
        }
    }
    failed = 1;
    return '?';
}

static int skip_until(const char *end)
{
    unsigned matched = 0;
    int ch;
    while ((ch = getc(input)) != EOF) {
        if (ch == end[matched]) {
            if (!end[++matched])
                return 1;
        } else {
            matched = ch == end[0] ? 1 : 0;
        }
    }
    return 0;
}

static int pop_tag(const char *tag)
{
    if (!depth || strcmp(stack[depth - 1], tag))
        return 0;
    if (depth == block) {
        flush_word();
        end_paragraph();
        block = 0;
        heading = 0;
    }
    --depth;
    return 1;
}

static int tag_name_char(int ch)
{
    return ch != EOF && (isalnum(ch) || ch == '_' || ch == '-' ||
                         ch == ':' || ch == '.');
}

/* Return 2 at the end of the first body, 1 to continue, 0 for invalid XML. */
static int read_tag(void)
{
    char name[MAX_TAG], *tag;
    int ch = getc(input), quote = 0, prev = 0, closing = 0;
    unsigned n = 0;

    if (ch == '?')
        return skip_until("?>");
    if (ch == '!') {
        if (getc(input) != '-' || getc(input) != '-')
            return 0;   /* No DTDs or CDATA in this prototype. */
        return skip_until("-->");
    }
    if (ch == '/') {
        closing = 1;
        ch = getc(input);
    }
    while (tag_name_char(ch)) {
        if (n == MAX_TAG - 1)
            return 0;
        name[n++] = (char)ch;
        ch = getc(input);
    }
    if (!n)
        return 0;
    name[n] = 0;
    tag = strrchr(name, ':');
    tag = tag ? tag + 1 : name;
    while (ch != EOF) {
        if (quote) {
            if (ch == quote)
                quote = 0;
        } else if (ch == '"' || ch == '\'') {
            quote = ch;
        } else if (ch == '>') {
            break;
        }
        prev = ch;
        ch = getc(input);
    }
    if (ch == EOF)
        return 0;
    if (closing) {
        int done = body && depth == body;
        if (!pop_tag(name))
            return 0;
        return done ? 2 : 1;
    }
    if (depth == MAX_DEPTH || (!depth && strcmp(tag, "FictionBook")))
        return 0;
    strcpy(stack[depth++], name);
    if (depth == 2 && !strcmp(tag, "body"))
        body = depth;
    if (body && !block &&
        (!strcmp(tag, "p") || !strcmp(tag, "subtitle") ||
         !strcmp(tag, "v") || !strcmp(tag, "text-author"))) {
        const char *parent = depth > 1 ? stack[depth - 2] : "";
        const char *colon = strrchr(parent, ':');
        parent = colon ? colon + 1 : parent;
        heading = !strcmp(tag, "subtitle") || !strcmp(parent, "title");
        block = depth;
    }
    if (prev == '/')
        return pop_tag(name);
    return 1;
}

static int parse(void)
{
    int ch, result;
    while (!failed && (ch = getc(input)) != EOF) {
        if (ch == '<') {
            result = read_tag();
            if (result != 1)
                return result == 2 && !failed && pages;
        } else if (ch == '&') {
            text_char(entity());
        } else {
            text_char(utf_char(ch));
        }
    }
    return 0;
}

static void discard(void)
{
    unsigned n;
    for (n = 1; n <= pages; n++) {
        page_path(n);
        unlink(path);
    }
    rmdir(directory);
}

static int make_directory(void)
{
    unsigned attempt;
    for (attempt = 0; attempt < 16; attempt++) {
        sprintf(directory, "/tmp/fbr%u.%u", (unsigned)getpid(), attempt);
        if (!mkdir(directory, 0700))
            return 1;
        if (errno != EEXIST)
            return 0;
    }
    return 0;
}

static void measure(void)
{
    int status, result, child = fork();

    if (child == 0) {
        dup2(2, 1);
        execl("/bin/meminfo", "meminfo", (char *)0);
        _exit(127);
    }
    if (child < 0) {
        perror("meminfo fork");
        return;
    }
    do {
        result = waitpid(child, &status, 0);
    } while (result < 0 && errno == EINTR);
    if (result < 0 || status)
        fputs("Could not read memory statistics.\n", stderr);
}

int main(int argc, char **argv)
{
    int at = 1, convert_only = 0, measurement = 0, ok;
    const char *viewer = "/bin/webnx";

    while (at < argc && argv[at][0] == '-') {
        if (!strcmp(argv[at], "--direct"))
            viewer = "/bin/web";
        else if (!strcmp(argv[at], "--measure"))
            measurement = 1;
        else if (!strcmp(argv[at], "--convert-only"))
            convert_only = 1;
        else if (!strcmp(argv[at], "--")) {
            ++at;
            break;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[at]);
            return 2;
        }
        ++at;
    }
    if (argc != at + 1) {
        fputs("Usage: fbreader [--direct | --convert-only] [--measure] book.fb2\n", stderr);
        return 2;
    }
    input = fopen(argv[at], "r");
    if (!input) {
        perror(argv[at]);
        return 1;
    }
    if (!make_directory()) {
        perror("/tmp/fbr");
        fclose(input);
        return 1;
    }
    ok = parse() && !ferror(input);
    if (measurement && ok)
        measure();
    fclose(input);
    end_page(0);
    if (!ok || failed) {
        fputs("Could not convert the first FB2 body. Check input and disk space.\n", stderr);
        discard();
        return 1;
    }
    page_path(1);
    if (convert_only) {
        puts(path);
        return 0;
    }
    fprintf(stderr, "Book saved in %s\n", directory);
    /* ELKSWeb 0.7 stable still installs the original direct executable. */
    if (!strcmp(viewer, "/bin/web") && access(viewer, F_OK) < 0 &&
        errno == ENOENT && access("/bin/elksweb", X_OK) == 0)
        viewer = "/bin/elksweb";
    execl(viewer, viewer, path, (char *)0);
    if (errno == ENOENT)
        fprintf(stderr, "%s is missing. Run: ept install elksweb\n", viewer);
    else
        perror(viewer);
    return 1;
}
