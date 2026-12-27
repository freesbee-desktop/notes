#include "note_store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>

using namespace freesbee::notes;

namespace {

int g_failures = 0;

void expect(bool cond, const char *msg)
{
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

void testTitlePreviewAndStats()
{
    const QString md = QStringLiteral("# Hello Freesbee\n\nSecond line preview\n- [ ] Task one\n");
    expect(extractTitle(md) == QStringLiteral("Hello Freesbee"), "extractTitle strips #");
    expect(extractPreview(md) == QStringLiteral("Second line preview"), "extractPreview gets second line");

    const NoteStats st = computeStats(QStringLiteral("one two\nthree"));
    expect(st.words == 3 && st.characters == 13, "computeStats counts words and chars");

    expect(slugifyTitle(QStringLiteral("Freesbee 0.45.0 Launch!")) == QStringLiteral("freesbee-0-45-0-launch"), "slugifyTitle");
    expect(slugifyTitle(QStringLiteral("!!!")) == QStringLiteral("note"), "slugifyTitle fallback");
}

void testMarkdownAndChecklists()
{
    const QString md = QStringLiteral(
        "# Title\n"
        "Paragraph text\n"
        "- [ ] First task\n"
        "- [x] Second task\n"
        "```sh\n"
        "echo hi\n"
        "```\n"
        "---\n");

    const auto blocks = parseMarkdownBlocks(md);
    expect(blocks.size() == 6, "parsed 6 markdown blocks");
    expect(blocks[0].kind == QStringLiteral("heading") && blocks[0].text == QStringLiteral("Title"), "heading block");
    expect(blocks[2].kind == QStringLiteral("checklist") && !blocks[2].checked, "unchecked checklist block");
    expect(blocks[3].kind == QStringLiteral("checklist") && blocks[3].checked, "checked checklist block");
    expect(blocks[4].kind == QStringLiteral("code") && blocks[4].text == QStringLiteral("echo hi"), "code block");
    expect(blocks[5].kind == QStringLiteral("divider"), "divider block");

    const QString toggled1 = toggleChecklistAtLine(md, 2);
    expect(toggled1.contains(QStringLiteral("- [x] First task")), "toggle [ ] -> [x]");
    const QString toggled2 = toggleChecklistAtLine(toggled1, 2);
    expect(toggled2.contains(QStringLiteral("- [ ] First task")), "toggle [x] -> [ ]");
}

void testStorePersistenceAndPermissions()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "temp dir created");

    const QString dirPath = tmp.path() + QStringLiteral("/notes_data");
    NoteStore store(dirPath);
    expect(store.ensureDirectory(), "ensureDirectory succeeds");

    struct stat dst{};
    expect(::stat(QFile::encodeName(dirPath).constData(), &dst) == 0 && (dst.st_mode & 0777) == 0700,
           "notes directory has 0700 permissions");

    NoteRecord n1;
    n1.id = store.allocateNewId(QStringLiteral("My First Note"));
    n1.content = QStringLiteral("# My First Note\n\nBody text");
    n1.pinned = true;
    n1.modifiedAt = QDateTime::currentDateTime();

    QString err;
    expect(store.save(n1, &err), "save pinned note");

    const QString fullPath = QDir(dirPath).filePath(n1.id);
    struct stat fst{};
    expect(::stat(QFile::encodeName(fullPath).constData(), &fst) == 0 && (fst.st_mode & 0777) == 0600,
           "saved note file has 0600 permissions");

    const auto loaded = store.loadAll();
    expect(loaded.size() == 1, "loadAll returns 1 note");
    expect(loaded[0].pinned, "pinned flag round-trips via frontmatter");
    expect(loaded[0].content == n1.content, "note content round-trips exactly");

    const QString expPath = tmp.path() + QStringLiteral("/exported");
    expect(store.exportToFile(n1, expPath, &err), "exportToFile succeeds");
    expect(QFileInfo::exists(expPath + QStringLiteral(".md")), "export appends .md suffix");

    expect(store.remove(n1.id, &err), "remove deletes note");
    expect(store.loadAll().isEmpty(), "loadAll empty after delete");
}

void testSecurityBoundaries()
{
    // 1. Strict note ID validation (blocks traversal, hidden files, slashes, bad extensions)
    expect(isValidNoteId(QStringLiteral("my-note_1.md")), "valid note id accepted");
    expect(!isValidNoteId(QStringLiteral("../etc/passwd.md")), "traversal note id rejected");
    expect(!isValidNoteId(QStringLiteral("sub/note.md")), "slash in note id rejected");
    expect(!isValidNoteId(QStringLiteral(".hidden.md")), "hidden note id rejected");
    expect(!isValidNoteId(QStringLiteral("note.txt")), "non-md extension rejected");
    expect(!isValidNoteId(QStringLiteral("bad..note.md")), "double-dot rejected");

    // 2. Store refuses path traversal on save/remove and refuses symlinks
    QTemporaryDir tmp;
    expect(tmp.isValid(), "security temp dir created");
    NoteStore store(tmp.path() + QStringLiteral("/store"));
    expect(store.ensureDirectory(), "security store dir created");

    NoteRecord bad;
    bad.id = QStringLiteral("../escape.md");
    bad.content = QStringLiteral("evil");
    expect(!store.save(bad), "store.save rejects traversal ID");
    expect(!QFileInfo::exists(tmp.path() + QStringLiteral("/escape.md")), "no file written outside store");
    expect(!store.remove(QStringLiteral("../escape.md")), "store.remove rejects traversal ID");

    // Symlink placed inside notes dir must never be loaded or deleted
    const QString outside = tmp.path() + QStringLiteral("/outside.md");
    {
        QFile f(outside);
        expect(f.open(QIODevice::WriteOnly), "create outside.md");
        f.write("# Outside secret\n");
    }
    const QString linkPath = store.directory() + QStringLiteral("/link.md");
    expect(QFile::link(outside, linkPath), "create symlink inside store");
    expect(store.loadAll().isEmpty(), "store.loadAll ignores symlinks");
    expect(!store.remove(QStringLiteral("link.md")), "store.remove refuses symlink");

    // 3. External URL validation
    expect(isSafeExternalUrl(QStringLiteral("https://github.com/freesbee-desktop/notes")), "valid https URL accepted");
    expect(!isSafeExternalUrl(QStringLiteral("http://github.com/freesbee-desktop/notes")), "plain http rejected");
    expect(!isSafeExternalUrl(QStringLiteral("file:///etc/passwd")), "file:// rejected");
    expect(!isSafeExternalUrl(QStringLiteral("javascript:alert(1)")), "javascript: rejected");
    expect(!isSafeExternalUrl(QStringLiteral("https://user:pass@github.com/")), "userinfo rejected");

    // 4. Export rejects remote URIs and symlinks
    expect(!store.exportToFile(bad, QStringLiteral("https://evil.example/out.md")), "export rejects https://");
    expect(!store.exportToFile(bad, QStringLiteral("file:///tmp/out.md")), "export rejects file://");
    const QString expLink = tmp.path() + QStringLiteral("/export_link.md");
    expect(QFile::link(outside, expLink), "create export symlink");
    expect(!store.exportToFile(bad, expLink), "export refuses symlink target");

    // 5. BiDi / control char sanitization & raw HTML treated as literal plain text
    const QString dirty = QStringLiteral("Title\u202Egnp.exe\x1B[31m\nnext");
    const QString clean = sanitizeLine(dirty);
    expect(!clean.contains(QChar(0x202E)), "BiDi RLO stripped");
    expect(!clean.contains(QLatin1Char('\x1B')), "ANSI ESC stripped");

    const auto htmlBlocks = parseMarkdownBlocks(QStringLiteral("<script>alert(1)</script>\n<img src=x onerror=alert(1)>"));
    expect(htmlBlocks.size() == 2 && htmlBlocks[0].kind == QStringLiteral("paragraph"),
           "HTML tags stay literal plain-text paragraphs");
}

// The header Notes writes for "pinned" must never swallow lines the user
// typed: a note that opens with a divider, or another tool's front matter.
void testHeaderRoundTrip()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QString typed = QStringLiteral("---\nFlight AB123, seat 14C\n---\nPack the charger\n");
    for (const bool pinned : {false, true}) {
        const NoteRecord note{QStringLiteral("trip.md"), typed, pinned, now};
        const NoteRecord back = parseNoteFile(note.id, serializeNoteFile(note), now);
        expect(back.content == typed, "a note starting with --- keeps its first lines");
        expect(back.pinned == pinned, "pinned survives next to a leading divider");
    }

    const QString foreign = QStringLiteral("---\ntitle: Trip\n---\nBody\n");
    expect(parseNoteFile(QStringLiteral("a.md"), foreign, now).content == foreign,
           "another tool's front matter stays part of the note");

    const NoteRecord plain{QStringLiteral("b.md"), QStringLiteral("# Plain\n"), false, now};
    expect(serializeNoteFile(plain) == plain.content, "an ordinary unpinned note is written as is");
}

void testDatesFollowLocale()
{
    const QDateTime now(QDate(2026, 12, 27), QTime(10, 0));
    const QDateTime dec24(QDate(2026, 12, 24), QTime(9, 0));
    QLocale::setDefault(QLocale(QLocale::Portuguese, QLocale::Brazil));
    expect(formatRelativeDate(dec24, now).startsWith(QStringLiteral("24 ")), "pt_BR puts the day first");
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    expect(formatRelativeDate(dec24, now) == QStringLiteral("Dec 24"), "en_US puts the month first");
    QLocale::setDefault(QLocale::c());
}

void testTrashAndEmptyNotes()
{
    QTemporaryDir tmp;
    NoteStore store(tmp.path() + QStringLiteral("/notes"));
    const QDateTime now = QDateTime::currentDateTime();
    QString err;

    store.save({QStringLiteral("keep.md"), QStringLiteral("# Keep\n"), false, now}, &err);
    expect(store.remove(QStringLiteral("keep.md"), &err), "remove moves the note to the Trash");
    const QString trashed = qEnvironmentVariable("XDG_DATA_HOME") + QStringLiteral("/Trash/files/keep.md");
    expect(QFileInfo::exists(trashed), "the removed note is in the Trash");

    store.save({QStringLiteral("blank.md"), QStringLiteral("  \n"), false, now}, &err);
    store.save({QStringLiteral("full.md"), QStringLiteral("text"), false, now}, &err);
    expect(store.removeEmpty(QStringLiteral("blank.md")) && !QFileInfo::exists(store.directory() + QStringLiteral("/blank.md")),
           "removeEmpty deletes an empty note");
    expect(!store.removeEmpty(QStringLiteral("full.md")) && QFileInfo::exists(store.directory() + QStringLiteral("/full.md")),
           "removeEmpty never deletes a note with text");
}

} // namespace

int main()
{
    QLocale::setDefault(QLocale::c());
    // The Trash goes under XDG_DATA_HOME: keep it in a temporary folder.
    QTemporaryDir dataHome;
    qputenv("XDG_DATA_HOME", QFile::encodeName(dataHome.path()));

    testHeaderRoundTrip();
    testDatesFollowLocale();
    testTrashAndEmptyNotes();

    testTitlePreviewAndStats();
    testMarkdownAndChecklists();
    testStorePersistenceAndPermissions();
    testSecurityBoundaries();

    if (g_failures > 0) {
        std::fprintf(stderr, "%d test(s) failed.\n", g_failures);
        return EXIT_FAILURE;
    }
    std::printf("All notes_core tests passed.\n");
    return EXIT_SUCCESS;
}
