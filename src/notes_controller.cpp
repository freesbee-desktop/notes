#include "notes_controller.h"

#include <QDesktopServices>
#include <QDir>
#include <QLocale>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>
#include <algorithm>

using namespace freesbee::notes;

NotesController::NotesController(bool demoMode,
                                 bool startDark,
                                 bool startPreview,
                                 bool createNewOnStart,
                                 const QString &initialTitle,
                                 QObject *parent)
    : QObject(parent)
    , m_demoMode(demoMode)
    , m_startDark(startDark)
    , m_startPreview(startPreview)
    , m_startWithNew(createNewOnStart)
    , m_store(NoteStore::defaultNotesDirectory())
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(400);
    connect(&m_saveTimer, &QTimer::timeout, this, &NotesController::flushSave);
    m_listTimer.setSingleShot(true);
    m_listTimer.setInterval(250);
    connect(&m_listTimer, &QTimer::timeout, this, [this]() {
        sortNotes();
        rebuildLists();
    });
    m_previewVisible = startPreview;

    if (m_demoMode) {
        m_notes = NoteStore::demoNotes();
    } else {
        m_store.ensureDirectory();
        m_notes = m_store.loadAll();
    }

    sortNotes();

    if (createNewOnStart) {
        createNote(initialTitle);
    } else if (m_notes.isEmpty()) {
        createNote();
    } else {
        m_selectedId = m_notes.first().id;
        rebuildLists();
        rebuildPreviewBlocks();
    }
}

NotesController::~NotesController()
{
    flushSave();
    dropIfEmpty(m_selectedId);
}

QString NotesController::appVersion() const
{
    return QStringLiteral(NOTES_VERSION);
}

void NotesController::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query)
        return;
    m_searchQuery = query;
    emit searchQueryChanged();
    rebuildLists();
}

QString NotesController::currentContent() const
{
    const int idx = findNoteIndex(m_selectedId);
    return idx >= 0 ? m_notes[idx].content : QString();
}

bool NotesController::currentPinned() const
{
    const int idx = findNoteIndex(m_selectedId);
    return idx >= 0 ? m_notes[idx].pinned : false;
}

QString NotesController::savedStatusText() const
{
    const int idx = findNoteIndex(m_selectedId);
    if (idx < 0)
        return {};
    if (m_dirty)
        return tr("Saving…");

    const QDateTime &dt = m_notes[idx].modifiedAt;
    const QString rel = formatRelativeDate(dt);
    const QString timeStr = QLocale().toString(dt.time(), QLocale::ShortFormat);
    return tr("Saved · %1, %2").arg(rel, timeStr);
}

QString NotesController::statsText() const
{
    const int idx = findNoteIndex(m_selectedId);
    if (idx < 0)
        return {};
    const NoteStats st = computeStats(m_notes[idx].content);
    const QString w = st.words == 1 ? tr("1 word") : tr("%1 words").arg(st.words);
    const QString c = st.characters == 1 ? tr("1 character") : tr("%1 characters").arg(st.characters);
    return QStringLiteral("%1 · %2").arg(w, c);
}

QString NotesController::exportDefaultFolder() const
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return docs.isEmpty() ? QDir::homePath() : docs;
}

int NotesController::findNoteIndex(const QString &id) const
{
    for (int i = 0; i < m_notes.size(); ++i) {
        if (m_notes[i].id == id)
            return i;
    }
    return -1;
}

void NotesController::sortNotes()
{
    std::stable_sort(m_notes.begin(), m_notes.end(), [](const NoteRecord &a, const NoteRecord &b) {
        if (a.pinned != b.pinned)
            return a.pinned && !b.pinned;
        return a.modifiedAt > b.modifiedAt;
    });
}

void NotesController::rebuildLists()
{
    const QString needle = m_searchQuery.trimmed().toLower();
    m_pinnedNotes.clear();
    m_regularNotes.clear();

    const QDateTime now = QDateTime::currentDateTime();
    for (const NoteRecord &note : m_notes) {
        const Summary &summary = summaryFor(note);
        const QString &title = summary.title;
        const QString &preview = summary.preview;
        if (!needle.isEmpty()) {
            const bool match = title.toLower().contains(needle) ||
                               note.content.toLower().contains(needle);
            if (!match)
                continue;
        }

        QVariantMap row;
        row.insert(QStringLiteral("id"), note.id);
        row.insert(QStringLiteral("title"), title);
        row.insert(QStringLiteral("preview"), preview);
        row.insert(QStringLiteral("dateText"), formatRelativeDate(note.modifiedAt, now));
        row.insert(QStringLiteral("pinned"), note.pinned);

        if (note.pinned)
            m_pinnedNotes.append(row);
        else
            m_regularNotes.append(row);
    }

    emit notesChanged();
}

const NotesController::Summary &NotesController::summaryFor(const NoteRecord &note) const
{
    auto it = m_summaries.find(note.id);
    if (it == m_summaries.end())
        it = m_summaries.insert(note.id, {extractTitle(note.content), extractPreview(note.content)});
    return *it;
}

void NotesController::setPreviewVisible(bool visible)
{
    if (m_previewVisible == visible)
        return;
    m_previewVisible = visible;
    emit previewVisibleChanged();
    if (visible)
        rebuildPreviewBlocks();
}

void NotesController::rebuildPreviewBlocks()
{
    m_previewBlocks.clear();
    const int idx = findNoteIndex(m_selectedId);
    if (idx >= 0 && m_previewVisible) {
        const auto blocks = parseMarkdownBlocks(m_notes[idx].content);
        m_previewBlocks.reserve(blocks.size());
        for (const MarkdownBlock &b : blocks) {
            QVariantMap item;
            item.insert(QStringLiteral("kind"), b.kind);
            item.insert(QStringLiteral("text"), b.text);
            item.insert(QStringLiteral("checked"), b.checked);
            item.insert(QStringLiteral("lineIndex"), b.lineIndex);
            m_previewBlocks.append(item);
        }
    }
    emit contentMetricsChanged();
}

void NotesController::persistIndex(int idx)
{
    if (m_demoMode || idx < 0 || idx >= m_notes.size())
        return;
    QString err;
    if (!m_store.save(m_notes[idx], &err))
        setError(err);
}

void NotesController::selectNote(const QString &id)
{
    if (id == m_selectedId)
        return;
    flushSave();
    if (findNoteIndex(id) < 0)
        return;
    const QString previous = m_selectedId;
    m_selectedId = id;
    dropIfEmpty(previous);
    emit selectionChanged();
    emit saveStateChanged();
    rebuildPreviewBlocks();
}

void NotesController::createNote(const QString &initialTitle)
{
    flushSave();
    clearError();
    dropIfEmpty(m_selectedId);

    NoteRecord rec;
    const QString cleanTitle = sanitizeLine(initialTitle, 100);
    rec.id = m_store.allocateNewId(cleanTitle);
    rec.content = cleanTitle.isEmpty() ? QString() : (QStringLiteral("# ") + cleanTitle + QStringLiteral("\n\n"));
    rec.pinned = false;
    rec.modifiedAt = QDateTime::currentDateTime();

    m_notes.prepend(rec);
    sortNotes();
    m_selectedId = rec.id;

    // An empty note reaches the disk only once something is typed in it.
    if (!rec.content.isEmpty())
        persistIndex(findNoteIndex(rec.id));
    rebuildLists();
    emit selectionChanged();
    emit saveStateChanged();
    rebuildPreviewBlocks();
    emit focusEditorRequested();
}

void NotesController::updateCurrentContent(const QString &text)
{
    const int idx = findNoteIndex(m_selectedId);
    if (idx < 0 || m_notes[idx].content == text)
        return;

    m_notes[idx].content = text;
    m_notes[idx].modifiedAt = QDateTime::currentDateTime();
    m_dirty = true;
    contentEdited(idx);

    // The list catches up once typing pauses, not on every key.
    m_listTimer.start();
    rebuildPreviewBlocks();
    emit saveStateChanged();
    m_saveTimer.start();
}

void NotesController::contentEdited(int idx)
{
    m_summaries.remove(m_notes[idx].id);
}

// Leaving a note with nothing in it removes it, as Ctrl+N or --new without
// typing would otherwise leave empty files behind.
void NotesController::dropIfEmpty(const QString &id)
{
    const int idx = findNoteIndex(id);
    if (idx < 0 || !m_notes[idx].content.trimmed().isEmpty())
        return;
    if (!m_demoMode && !m_store.removeEmpty(id))
        return;
    m_notes.removeAt(idx);
    m_summaries.remove(id);
    if (m_selectedId == id)
        m_selectedId = m_notes.isEmpty() ? QString() : m_notes.first().id;
    rebuildLists();
}

void NotesController::togglePinCurrent()
{
    togglePinById(m_selectedId);
}

void NotesController::togglePinById(const QString &id)
{
    flushSave();
    const int idx = findNoteIndex(id);
    if (idx < 0)
        return;
    m_notes[idx].pinned = !m_notes[idx].pinned;
    persistIndex(idx);
    sortNotes();
    rebuildLists();
    if (id == m_selectedId)
        emit selectionChanged();
}

void NotesController::duplicateNoteById(const QString &id)
{
    flushSave();
    const int idx = findNoteIndex(id);
    if (idx < 0)
        return;

    NoteRecord copy = m_notes[idx];
    copy.id = m_store.allocateNewId(extractTitle(copy.content));
    copy.pinned = false;
    copy.modifiedAt = QDateTime::currentDateTime();

    m_notes.prepend(copy);
    sortNotes();
    m_selectedId = copy.id;
    persistIndex(findNoteIndex(copy.id));
    rebuildLists();
    emit selectionChanged();
    emit saveStateChanged();
    rebuildPreviewBlocks();
}

void NotesController::deleteNoteById(const QString &id)
{
    const int idx = findNoteIndex(id);
    if (idx < 0)
        return;

    if (id == m_selectedId) {
        // What was still waiting to be saved goes to the Trash with it.
        m_saveTimer.stop();
        if (m_dirty)
            persistIndex(idx);
        m_dirty = false;
    } else {
        flushSave(); // the open note keeps its last keystrokes
    }

    if (!m_demoMode) {
        QString err;
        if (!m_store.remove(id, &err)) {
            setError(err);
            return;
        }
    }

    m_notes.removeAt(idx);
    m_summaries.remove(id);
    if (m_selectedId == id) {
        if (!m_notes.isEmpty())
            m_selectedId = m_notes[qMin(idx, m_notes.size() - 1)].id;
        else
            m_selectedId.clear();
    }

    rebuildLists();
    emit selectionChanged();
    emit saveStateChanged();
    rebuildPreviewBlocks();
}

void NotesController::toggleChecklistLine(int lineIndex)
{
    const int idx = findNoteIndex(m_selectedId);
    if (idx < 0)
        return;
    const QString updated = toggleChecklistAtLine(m_notes[idx].content, lineIndex);
    if (updated == m_notes[idx].content)
        return;

    m_notes[idx].content = updated;
    m_notes[idx].modifiedAt = QDateTime::currentDateTime();
    contentEdited(idx);
    persistIndex(idx);
    sortNotes();
    rebuildLists();
    emit selectionChanged();
    emit saveStateChanged();
    rebuildPreviewBlocks();
}

void NotesController::flushSave()
{
    m_saveTimer.stop();
    if (!m_dirty)
        return;
    const int idx = findNoteIndex(m_selectedId);
    m_dirty = false;
    if (idx >= 0)
        persistIndex(idx);
    emit saveStateChanged();
}

bool NotesController::exportCurrent(const QString &targetPath)
{
    flushSave();
    const int idx = findNoteIndex(m_selectedId);
    if (idx < 0)
        return false;
    QString err;
    if (!m_store.exportToFile(m_notes[idx], targetPath, &err)) {
        setError(err);
        return false;
    }
    return true;
}

void NotesController::setError(const QString &message)
{
    m_errorMessage = message;
    emit errorMessageChanged();
}

void NotesController::clearError()
{
    if (m_errorMessage.isEmpty())
        return;
    m_errorMessage.clear();
    emit errorMessageChanged();
}

void NotesController::handleRequest(const QStringList &arguments)
{
    bool wantsNew = false;
    QStringList words;
    for (const QString &arg : arguments) {
        if (arg == QStringLiteral("-n") || arg == QStringLiteral("--new"))
            wantsNew = true;
        else if (!arg.startsWith(QLatin1Char('-')))
            words.append(arg);
    }
    if (wantsNew)
        createNote(words.join(QLatin1Char(' ')));
}

void NotesController::openExternalUrl(const QString &url)
{
    if (!isSafeExternalUrl(url))
        return;
    QDesktopServices::openUrl(QUrl(url, QUrl::StrictMode));
}
