#include "note_store.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

#include <sys/stat.h>

namespace freesbee::notes {

namespace {

constexpr qint64 kMaxNoteFileBytes = 4LL * 1024LL * 1024LL; // 4 MiB per note
constexpr int kMaxNotesLoaded = 5000;

QString stripMarkdownPrefix(QString line)
{
    line = line.trimmed();
    while (line.startsWith(QLatin1Char('#')))
        line.remove(0, 1);
    line = line.trimmed();

    if (line.startsWith(QStringLiteral("- [x] "), Qt::CaseInsensitive) ||
        line.startsWith(QStringLiteral("- [ ] ")) ||
        line.startsWith(QStringLiteral("* [x] "), Qt::CaseInsensitive) ||
        line.startsWith(QStringLiteral("* [ ] "))) {
        line = line.mid(6).trimmed();
    } else if (line.startsWith(QStringLiteral("- ")) || line.startsWith(QStringLiteral("* "))) {
        line = line.mid(2).trimmed();
    }
    return line;
}

} // namespace

QString sanitizeLine(const QString &raw, int maxLength)
{
    QString out;
    out.reserve(qMin(raw.size(), maxLength));
    for (const QChar ch : raw) {
        if (out.size() >= maxLength)
            break;
        const ushort code = ch.unicode();
        if (code < 0x20 || code == 0x7F) {
            if (code == '\t' || code == '\n' || code == '\r')
                out.append(QLatin1Char(' '));
            continue;
        }
        // Strip Unicode BiDi override characters.
        if ((code >= 0x202A && code <= 0x202E) || (code >= 0x2066 && code <= 0x2069))
            continue;
        out.append(ch);
    }
    return out.trimmed();
}

QString extractTitle(const QString &content)
{
    const QStringList lines = content.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString clean = sanitizeLine(stripMarkdownPrefix(raw), 100);
        if (!clean.isEmpty())
            return clean;
    }
    return QCoreApplication::translate("NoteStore", "Untitled Note");
}

QString extractPreview(const QString &content)
{
    const QStringList lines = content.split(QLatin1Char('\n'));
    bool foundTitle = false;
    for (const QString &raw : lines) {
        const QString clean = sanitizeLine(stripMarkdownPrefix(raw), 120);
        if (clean.isEmpty())
            continue;
        if (!foundTitle) {
            foundTitle = true;
            continue;
        }
        if (clean.startsWith(QStringLiteral("```")))
            continue;
        return clean;
    }
    return QCoreApplication::translate("NoteStore", "No additional text");
}

NoteStats computeStats(const QString &content)
{
    NoteStats s;
    s.characters = content.size();
    bool inWord = false;
    for (const QChar ch : content) {
        if (ch.isSpace()) {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++s.words;
        }
    }
    return s;
}

QString slugifyTitle(const QString &title)
{
    QString out;
    out.reserve(48);
    bool lastDash = false;
    for (const QChar ch : title.toLower()) {
        if (out.size() >= 48)
            break;
        if ((ch >= QLatin1Char('a') && ch <= QLatin1Char('z')) ||
            (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))) {
            out.append(ch);
            lastDash = false;
        } else if (!out.isEmpty() && !lastDash) {
            out.append(QLatin1Char('-'));
            lastDash = true;
        }
    }
    while (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    return out.isEmpty() ? QStringLiteral("note") : out;
}

bool isValidNoteId(const QString &id)
{
    if (id.isEmpty() || id.size() > 140 || !id.endsWith(QStringLiteral(".md")))
        return false;
    if (id.startsWith(QLatin1Char('.')) || id.contains(QStringLiteral("..")))
        return false;
    for (const QChar ch : id) {
        const bool ok = (ch >= QLatin1Char('a') && ch <= QLatin1Char('z')) ||
                        (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z')) ||
                        (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) ||
                        ch == QLatin1Char('-') || ch == QLatin1Char('_') || ch == QLatin1Char('.');
        if (!ok)
            return false;
    }
    return true;
}

bool isSafeExternalUrl(const QString &url)
{
    if (url.isEmpty() || url.size() > 2048)
        return false;
    for (const QChar ch : url) {
        if (ch.unicode() <= 0x20 || ch.unicode() == 0x7F)
            return false;
    }
    const QUrl parsed(url, QUrl::StrictMode);
    if (!parsed.isValid() || parsed.scheme() != QStringLiteral("https"))
        return false;
    if (parsed.host().isEmpty() || !parsed.userInfo().isEmpty())
        return false;
    return true;
}

namespace {

// The only header Notes writes and reads back: "---", one pinned line, "---".
// Anything else at the top of a file (a divider the user typed, another
// tool's front matter) is part of the note and stays in it.
bool isOurHeader(const QString &header)
{
    const QString line = header.trimmed().toLower();
    return line == QStringLiteral("pinned: true") || line == QStringLiteral("pinned: false");
}

} // namespace

QString serializeNoteFile(const NoteRecord &note)
{
    // A note that itself starts with "---" gets the header too, so reading
    // the file back cannot take its first lines for one.
    if (!note.pinned && !note.content.startsWith(QStringLiteral("---")))
        return note.content;
    return (note.pinned ? QStringLiteral("---\npinned: true\n---\n\n")
                        : QStringLiteral("---\npinned: false\n---\n\n"))
        + note.content;
}

NoteRecord parseNoteFile(const QString &id, const QString &raw, const QDateTime &modifiedAt)
{
    NoteRecord rec;
    rec.id = id;
    rec.modifiedAt = modifiedAt;

    QString normalized = raw;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));

    if (normalized.startsWith(QStringLiteral("---\n"))) {
        const qsizetype endIdx = normalized.indexOf(QStringLiteral("\n---\n"), 4);
        const QString header = endIdx > 0 ? normalized.mid(4, endIdx - 4) : QString();
        if (endIdx > 0 && isOurHeader(header)) {
            rec.pinned = header.trimmed().toLower() == QStringLiteral("pinned: true");
            QString body = normalized.mid(endIdx + 5);
            if (body.startsWith(QLatin1Char('\n')))
                body.remove(0, 1);
            rec.content = body;
            return rec;
        }
    }

    rec.content = normalized;
    return rec;
}

QVector<MarkdownBlock> parseMarkdownBlocks(const QString &content)
{
    QVector<MarkdownBlock> blocks;
    const QStringList lines = content.split(QLatin1Char('\n'));

    bool inCode = false;
    QStringList codeLines;

    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines[i];
        const QString trimmed = line.trimmed();

        if (trimmed.startsWith(QStringLiteral("```"))) {
            if (inCode) {
                blocks.append({QStringLiteral("code"), codeLines.join(QLatin1Char('\n')), false, i});
                codeLines.clear();
                inCode = false;
            } else {
                inCode = true;
                codeLines.clear();
            }
            continue;
        }

        if (inCode) {
            codeLines.append(line);
            continue;
        }

        if (trimmed.isEmpty())
            continue;

        if (trimmed == QStringLiteral("---") || trimmed == QStringLiteral("***")) {
            blocks.append({QStringLiteral("divider"), {}, false, i});
        } else if (trimmed.startsWith(QStringLiteral("# "))) {
            blocks.append({QStringLiteral("heading"), trimmed.mid(2).trimmed(), false, i});
        } else if (trimmed.startsWith(QStringLiteral("## ")) || trimmed.startsWith(QStringLiteral("### "))) {
            int pos = 0;
            while (pos < trimmed.size() && trimmed[pos] == QLatin1Char('#'))
                ++pos;
            blocks.append({QStringLiteral("subheading"), trimmed.mid(pos).trimmed(), false, i});
        } else if (trimmed.startsWith(QStringLiteral("- [x] "), Qt::CaseInsensitive) ||
                   trimmed.startsWith(QStringLiteral("* [x] "), Qt::CaseInsensitive)) {
            blocks.append({QStringLiteral("checklist"), trimmed.mid(6).trimmed(), true, i});
        } else if (trimmed.startsWith(QStringLiteral("- [ ] ")) ||
                   trimmed.startsWith(QStringLiteral("* [ ] "))) {
            blocks.append({QStringLiteral("checklist"), trimmed.mid(6).trimmed(), false, i});
        } else if (trimmed.startsWith(QStringLiteral("- ")) || trimmed.startsWith(QStringLiteral("* "))) {
            blocks.append({QStringLiteral("bullet"), trimmed.mid(2).trimmed(), false, i});
        } else {
            blocks.append({QStringLiteral("paragraph"), trimmed, false, i});
        }
    }

    if (inCode && !codeLines.isEmpty())
        blocks.append({QStringLiteral("code"), codeLines.join(QLatin1Char('\n')), false, static_cast<int>(lines.size() - 1)});

    return blocks;
}

QString toggleChecklistAtLine(const QString &content, int lineIndex)
{
    QStringList lines = content.split(QLatin1Char('\n'));
    if (lineIndex < 0 || lineIndex >= lines.size())
        return content;

    QString &line = lines[lineIndex];
    const qsizetype openPos = line.indexOf(QStringLiteral("[ ] "));
    const qsizetype doneLower = line.indexOf(QStringLiteral("[x] "));
    const qsizetype doneUpper = line.indexOf(QStringLiteral("[X] "));

    if (openPos >= 0 && openPos <= 6) {
        line.replace(openPos, 4, QStringLiteral("[x] "));
    } else if (doneLower >= 0 && doneLower <= 6) {
        line.replace(doneLower, 4, QStringLiteral("[ ] "));
    } else if (doneUpper >= 0 && doneUpper <= 6) {
        line.replace(doneUpper, 4, QStringLiteral("[ ] "));
    }
    return lines.join(QLatin1Char('\n'));
}

QString formatRelativeDate(const QDateTime &dt, const QDateTime &now)
{
    if (!dt.isValid())
        return {};
    const qint64 days = dt.date().daysTo(now.date());
    if (days == 0)
        return QCoreApplication::translate("NoteStore", "Today");
    if (days == 1)
        return QCoreApplication::translate("NoteStore", "Yesterday");
    // Day before month where the locale writes it so ("24 dez." in Portuguese,
    // "Dec 24" in English); Qt has no short date without the year.
    const QLocale locale;
    const QString shortFormat = locale.dateFormat(QLocale::ShortFormat);
    const bool dayFirst = shortFormat.indexOf(QLatin1Char('d')) < shortFormat.indexOf(QLatin1Char('M'));
    if (dt.date().year() == now.date().year())
        return locale.toString(dt.date(), dayFirst ? QStringLiteral("d MMM") : QStringLiteral("MMM d"));
    return locale.toString(dt.date(), dayFirst ? QStringLiteral("d MMM yyyy") : QStringLiteral("MMM d, yyyy"));
}

QString NoteStore::defaultNotesDirectory()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!base.isEmpty())
        return QDir(base).filePath(QStringLiteral("freesbee-notes"));
    return QDir::home().filePath(QStringLiteral(".local/share/freesbee-notes"));
}

NoteStore::NoteStore(const QString &directory)
    : m_dir(directory)
{
}

bool NoteStore::ensureDirectory()
{
    QDir d(m_dir);
    if (!d.exists() && !d.mkpath(QStringLiteral(".")))
        return false;
    // Enforce private 0700 directory permissions for local notes.
    ::chmod(QFile::encodeName(m_dir).constData(), 0700);
    return true;
}

QVector<NoteRecord> NoteStore::loadAll() const
{
    QVector<NoteRecord> out;
    const QDir dir(m_dir);
    if (!dir.exists())
        return out;

    const QFileInfoList entries = dir.entryInfoList(
        {QStringLiteral("*.md")},
        QDir::Files | QDir::Readable | QDir::NoSymLinks,
        QDir::Time);

    const int limit = qMin(entries.size(), kMaxNotesLoaded);
    out.reserve(limit);

    for (int i = 0; i < limit; ++i) {
        const QFileInfo &fi = entries[i];
        if (!isValidNoteId(fi.fileName()) || fi.size() > kMaxNoteFileBytes)
            continue;
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QString raw = QString::fromUtf8(f.read(kMaxNoteFileBytes));
        out.append(parseNoteFile(fi.fileName(), raw, fi.lastModified()));
    }

    std::stable_sort(out.begin(), out.end(), [](const NoteRecord &a, const NoteRecord &b) {
        if (a.pinned != b.pinned)
            return a.pinned && !b.pinned;
        return a.modifiedAt > b.modifiedAt;
    });

    return out;
}

bool NoteStore::save(const NoteRecord &note, QString *errorOut)
{
    if (!isValidNoteId(note.id)) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Invalid note filename.");
        return false;
    }
    if (!ensureDirectory()) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Could not create notes directory.");
        return false;
    }

    const QString path = QDir(m_dir).filePath(note.id);
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Could not save note.");
        return false;
    }

    const QByteArray payload = serializeNoteFile(note).toUtf8();
    if (out.write(payload) != payload.size()) {
        out.cancelWriting();
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Disk write failed while saving note.");
        return false;
    }

    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (!out.commit()) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Could not commit saved note.");
        return false;
    }
    ::chmod(QFile::encodeName(path).constData(), 0600);
    return true;
}

bool NoteStore::remove(const QString &id, QString *errorOut)
{
    if (!isValidNoteId(id)) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Invalid note filename.");
        return false;
    }
    const QString path = QDir(m_dir).filePath(id);
    const QFileInfo fi(path);
    if (!fi.exists())
        return true;
    if (fi.isSymLink() || !fi.isFile()) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Refused to remove non-regular file.");
        return false;
    }
    // To the Trash, where Files can put it back.
    if (!QFile::moveToTrash(path)) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Could not move the note to the Trash.");
        return false;
    }
    return true;
}

bool NoteStore::removeEmpty(const QString &id)
{
    if (!isValidNoteId(id))
        return false;
    const QString path = QDir(m_dir).filePath(id);
    const QFileInfo fi(path);
    if (!fi.exists())
        return true;
    if (fi.isSymLink() || !fi.isFile())
        return false;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || !parseNoteFile(id, QString::fromUtf8(f.read(kMaxNoteFileBytes)), {}).content.trimmed().isEmpty())
        return false; // only ever a note with nothing in it
    f.close();
    return QFile::remove(path);
}

QString NoteStore::allocateNewId(const QString &titleHint) const
{
    const QString base = slugifyTitle(titleHint.isEmpty()
        ? QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-hhmmss"))
        : titleHint);
    const QDir d(m_dir);
    QString candidate = base + QStringLiteral(".md");
    if (!QFileInfo::exists(d.filePath(candidate)))
        return candidate;

    for (int n = 2; n < 10000; ++n) {
        candidate = QStringLiteral("%1-%2.md").arg(base).arg(n);
        if (!QFileInfo::exists(d.filePath(candidate)))
            return candidate;
    }
    return QStringLiteral("note-%1.md").arg(QDateTime::currentMSecsSinceEpoch());
}

bool NoteStore::exportToFile(const NoteRecord &note, const QString &targetPath, QString *errorOut) const
{
    QString path = targetPath.trimmed();
    if (path.isEmpty() || path.contains(QStringLiteral("://"))) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Only local files can be exported.");
        return false;
    }
    if (!path.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive) &&
        !path.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".md");
    }

    const QFileInfo targetInfo(path);
    if (targetInfo.isSymLink() || targetInfo.isDir()) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Refused to export to a symbolic link or directory.");
        return false;
    }

    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Could not export note to disk.");
        return false;
    }
    const QByteArray payload = note.content.toUtf8();
    if (out.write(payload) != payload.size() || !out.commit()) {
        out.cancelWriting();
        if (errorOut)
            *errorOut = QCoreApplication::translate("NoteStore", "Failed to write exported note.");
        return false;
    }
    return true;
}

QVector<NoteRecord> NoteStore::demoNotes()
{
    const QDateTime now = QDateTime::currentDateTime();
    return {
        {
            QStringLiteral("freesbee-0-45-0-launch.md"),
            QStringLiteral(
                "# Freesbee 0.45.0 Launch\n\n"
                "Final checklist before tagging the first public release across all "
                "standalone repositories and the main desktop shell.\n\n"
                "- [x] Ship Weather, Terminal, System Monitor, and Preview\n"
                "- [x] Add libarchive extract & compress support in Files\n"
                "- [x] Publish Freesbee Developer Guidelines\n"
                "- [ ] Build and verify Notes v0.45.0 on FreeBSD 15.1\n"
                "- [ ] Create ZFS boot environment before testing full install\n\n"
                "```sh\n"
                "# Snapshot before upgrading\n"
                "bectl create pre-0.45 && pkg upgrade\n"
                "```\n"),
            true,
            now
        },
        {
            QStringLiteral("zfs-snapshot-commands.md"),
            QStringLiteral(
                "# ZFS Snapshot Commands\n\n"
                "Handy OpenZFS maintenance commands for the FreeBSD workstation.\n\n"
                "```sh\n"
                "bectl list\n"
                "zfs snapshot -r zroot/usr/home@weekly\n"
                "zfs list -t snapshot\n"
                "```\n"),
            false,
            now.addDays(-1)
        },
        {
            QStringLiteral("weekend-reading-list.md"),
            QStringLiteral(
                "# Weekend Reading List\n\n"
                "- The Design and Implementation of the FreeBSD Operating System\n"
                "- FreeBSD Mastery: ZFS by Michael W. Lucas\n"
                "- Wayland protocol notes for wlroots compositors\n"),
            false,
            now.addDays(-3)
        },
        {
            QStringLiteral("server-firewall-rules.md"),
            QStringLiteral(
                "# Server Firewall Rules\n\n"
                "Minimal pf.conf baseline for desktop workstations.\n\n"
                "```pf\n"
                "block in all\n"
                "pass out all keep state\n"
                "```\n"),
            false,
            now.addDays(-6)
        },
        {
            QStringLiteral("shopping-and-errands.md"),
            QStringLiteral(
                "# Shopping & Errands\n\n"
                "- [ ] Coffee beans (medium roast)\n"
                "- [ ] USB-C braided cable\n"
                "- [x] Renew domain registration\n"),
            false,
            now.addDays(-9)
        }
    };
}

} // namespace freesbee::notes
