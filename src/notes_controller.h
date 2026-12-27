#pragma once

#include "note_store.h"

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class NotesController final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by main.cpp")

    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(bool demoMode READ demoMode CONSTANT)
    Q_PROPERTY(bool startDark READ startDark CONSTANT)
    Q_PROPERTY(bool startPreview READ startPreview CONSTANT)
    Q_PROPERTY(bool startWithNew READ startWithNew CONSTANT)

    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(QVariantList pinnedNotes READ pinnedNotes NOTIFY notesChanged)
    Q_PROPERTY(QVariantList regularNotes READ regularNotes NOTIFY notesChanged)
    Q_PROPERTY(int totalNoteCount READ totalNoteCount NOTIFY notesChanged)
    Q_PROPERTY(int visibleNoteCount READ visibleNoteCount NOTIFY notesChanged)

    Q_PROPERTY(QString selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(QString currentContent READ currentContent NOTIFY selectionChanged)
    Q_PROPERTY(bool currentPinned READ currentPinned NOTIFY selectionChanged)
    Q_PROPERTY(QString currentFileName READ currentFileName NOTIFY selectionChanged)
    Q_PROPERTY(QString savedStatusText READ savedStatusText NOTIFY saveStateChanged)
    Q_PROPERTY(bool hasUnsavedChanges READ hasUnsavedChanges NOTIFY saveStateChanged)
    Q_PROPERTY(QString statsText READ statsText NOTIFY contentMetricsChanged)
    Q_PROPERTY(QVariantList previewBlocks READ previewBlocks NOTIFY contentMetricsChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString exportDefaultFolder READ exportDefaultFolder CONSTANT)
    // Set by the view: the Markdown preview is parsed only while it shows.
    Q_PROPERTY(bool previewVisible READ previewVisible WRITE setPreviewVisible NOTIFY previewVisibleChanged)

public:
    explicit NotesController(bool demoMode,
                             bool startDark,
                             bool startPreview,
                             bool createNewOnStart,
                             const QString &initialTitle,
                             QObject *parent = nullptr);
    ~NotesController() override;

    QString appVersion() const;
    bool demoMode() const { return m_demoMode; }
    bool startDark() const { return m_startDark; }
    bool startPreview() const { return m_startPreview; }
    bool startWithNew() const { return m_startWithNew; }

    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    QVariantList pinnedNotes() const { return m_pinnedNotes; }
    QVariantList regularNotes() const { return m_regularNotes; }
    int totalNoteCount() const { return m_notes.size(); }
    int visibleNoteCount() const { return m_pinnedNotes.size() + m_regularNotes.size(); }

    QString selectedId() const { return m_selectedId; }
    bool hasSelection() const { return findNoteIndex(m_selectedId) >= 0; }
    QString currentContent() const;
    bool currentPinned() const;
    QString currentFileName() const { return m_selectedId; }
    QString savedStatusText() const;
    bool hasUnsavedChanges() const { return m_dirty; }
    QString statsText() const;
    QVariantList previewBlocks() const { return m_previewBlocks; }
    QString errorMessage() const { return m_errorMessage; }
    QString exportDefaultFolder() const;
    bool previewVisible() const { return m_previewVisible; }
    void setPreviewVisible(bool visible);

    Q_INVOKABLE void selectNote(const QString &id);
    Q_INVOKABLE void createNote(const QString &initialTitle = QString());
    Q_INVOKABLE void updateCurrentContent(const QString &text);
    Q_INVOKABLE void togglePinCurrent();
    Q_INVOKABLE void togglePinById(const QString &id);
    Q_INVOKABLE void deleteNoteById(const QString &id);
    Q_INVOKABLE void duplicateNoteById(const QString &id);
    Q_INVOKABLE void toggleChecklistLine(int lineIndex);
    Q_INVOKABLE void flushSave();
    Q_INVOKABLE bool exportCurrent(const QString &targetPath);
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void openExternalUrl(const QString &url);
    // A later launch's arguments (AppInstance.opened): --new [title] makes a
    // note in this window instead of a second process with its own copy.
    Q_INVOKABLE void handleRequest(const QStringList &arguments);

signals:
    void searchQueryChanged();
    void notesChanged();
    void selectionChanged();
    void saveStateChanged();
    void contentMetricsChanged();
    void errorMessageChanged();
    void focusEditorRequested();
    void previewVisibleChanged();

private:
    int findNoteIndex(const QString &id) const;
    void sortNotes();
    void rebuildLists();
    void rebuildPreviewBlocks();
    void persistIndex(int idx);
    void setError(const QString &message);
    void contentEdited(int idx);
    void dropIfEmpty(const QString &id);

    struct Summary {
        QString title;
        QString preview;
    };
    const Summary &summaryFor(const freesbee::notes::NoteRecord &note) const;

    bool m_demoMode = false;
    bool m_startDark = false;
    bool m_startPreview = false;
    bool m_startWithNew = false;

    freesbee::notes::NoteStore m_store;
    QVector<freesbee::notes::NoteRecord> m_notes;
    QString m_selectedId;
    QString m_searchQuery;

    QVariantList m_pinnedNotes;
    QVariantList m_regularNotes;
    QVariantList m_previewBlocks;

    // Title and preview per note id, so typing does not re-read every note.
    mutable QHash<QString, Summary> m_summaries;
    bool m_previewVisible = false;

    QTimer m_saveTimer;
    QTimer m_listTimer; // re-sorts and rebuilds the list once typing pauses
    bool m_dirty = false;
    QString m_errorMessage;
};
