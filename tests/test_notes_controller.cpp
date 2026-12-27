// NotesController without QML: what reaches the disk when notes are edited,
// deleted, left empty, or asked for by a second launch.
#include "notes_controller.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>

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

QString notesDir()
{
    return NoteStore::defaultNotesDirectory();
}

QByteArray readNote(const QString &id)
{
    QFile f(QDir(notesDir()).filePath(id));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void resetNotes(const QStringList &ids)
{
    QDir(notesDir()).removeRecursively();
    NoteStore store(notesDir());
    const QDateTime base = QDateTime::currentDateTime().addDays(-1);
    for (int i = 0; i < ids.size(); ++i)
        store.save({ids[i], QStringLiteral("# ") + ids[i] + QStringLiteral("\n"), false, base.addSecs(i)});
}

bool listed(const NotesController &c, const QString &id)
{
    for (const QVariant &row : c.pinnedNotes() + c.regularNotes()) {
        if (row.toMap().value(QStringLiteral("id")).toString() == id)
            return true;
    }
    return false;
}

// Deleting another note right after typing must not drop what was typed.
void testDeleteKeepsPendingEdits()
{
    resetNotes({QStringLiteral("a.md"), QStringLiteral("b.md")});
    NotesController c(false, false, false, false, {});
    c.selectNote(QStringLiteral("a.md"));
    c.updateCurrentContent(QStringLiteral("# a\nlast words"));
    c.deleteNoteById(QStringLiteral("b.md"));
    expect(readNote(QStringLiteral("a.md")) == "# a\nlast words", "the open note keeps its pending edit");
    expect(!QFileInfo::exists(QDir(notesDir()).filePath(QStringLiteral("b.md"))), "the other note left the folder");
}

void testEmptyNotesLeaveNothing()
{
    resetNotes({QStringLiteral("a.md")});
    NotesController c(false, false, false, false, {});
    c.createNote();
    const QString blank = c.selectedId();
    expect(!QFileInfo::exists(QDir(notesDir()).filePath(blank)), "a new empty note is not written yet");
    c.selectNote(QStringLiteral("a.md"));
    expect(!listed(c, blank), "leaving an empty note removes it from the list");

    c.createNote();
    const QString typed = c.selectedId();
    c.updateCurrentContent(QStringLiteral("x"));
    c.flushSave();
    c.updateCurrentContent(QString());
    c.flushSave();
    c.selectNote(QStringLiteral("a.md"));
    expect(!QFileInfo::exists(QDir(notesDir()).filePath(typed)), "a note emptied and left is removed from disk");
}

// A second launch with --new hands its arguments over: the note is made in
// the running window.
void testRequestFromSecondLaunch()
{
    resetNotes({QStringLiteral("a.md")});
    NotesController c(false, false, false, false, {});
    c.handleRequest({QStringLiteral("--new"), QStringLiteral("Groceries")});
    expect(c.currentContent() == QStringLiteral("# Groceries\n\n"), "--new with a title makes that note");
    const QString before = c.selectedId();
    c.handleRequest({});
    expect(c.selectedId() == before, "no arguments only brings the window forward");
}

} // namespace

int main(int argc, char **argv)
{
    QTemporaryDir dataHome;
    qputenv("XDG_DATA_HOME", QFile::encodeName(dataHome.path()));
    QCoreApplication app(argc, argv);

    testDeleteKeepsPendingEdits();
    testEmptyNotesLeaveNothing();
    testRequestFromSecondLaunch();

    if (g_failures > 0) {
        std::fprintf(stderr, "%d test(s) failed.\n", g_failures);
        return EXIT_FAILURE;
    }
    std::printf("All NotesController tests passed.\n");
    return EXIT_SUCCESS;
}
