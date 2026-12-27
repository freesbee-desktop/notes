#pragma once

#include "note_types.h"

#include <QDateTime>
#include <QString>
#include <QVector>

namespace freesbee::notes {

// Pure text & Markdown helpers (unit-tested in tests/test_notes.cpp).
QString extractTitle(const QString &content);
QString extractPreview(const QString &content);
NoteStats computeStats(const QString &content);
QString sanitizeLine(const QString &raw, int maxLength = 160);
QString slugifyTitle(const QString &title);
bool isValidNoteId(const QString &id);
bool isSafeExternalUrl(const QString &url);

QString serializeNoteFile(const NoteRecord &note);
NoteRecord parseNoteFile(const QString &id, const QString &raw, const QDateTime &modifiedAt);

QVector<MarkdownBlock> parseMarkdownBlocks(const QString &content);
QString toggleChecklistAtLine(const QString &content, int lineIndex);
QString formatRelativeDate(const QDateTime &dt, const QDateTime &now = QDateTime::currentDateTime());

// Local filesystem storage in $XDG_DATA_HOME/freesbee-notes/ (0700 dir, 0600 files).
class NoteStore {
public:
    explicit NoteStore(const QString &directory);

    QString directory() const { return m_dir; }
    bool ensureDirectory();

    QVector<NoteRecord> loadAll() const;
    bool save(const NoteRecord &note, QString *errorOut = nullptr);
    bool remove(const QString &id, QString *errorOut = nullptr); // to the Trash
    bool removeEmpty(const QString &id); // deletes the file only if the note is empty
    QString allocateNewId(const QString &titleHint = QString()) const;
    bool exportToFile(const NoteRecord &note, const QString &targetPath, QString *errorOut = nullptr) const;

    static QString defaultNotesDirectory();
    static QVector<NoteRecord> demoNotes();

private:
    QString m_dir;
};

} // namespace freesbee::notes
