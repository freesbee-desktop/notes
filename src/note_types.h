#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

namespace freesbee::notes {

struct NoteRecord {
    QString id;           // Safe filename without directory, e.g. "freesbee-0-45-0-launch.md"
    QString content;      // Raw markdown body (without frontmatter)
    bool pinned = false;
    QDateTime modifiedAt;
};

struct MarkdownBlock {
    // "heading", "subheading", "paragraph", "checklist", "bullet", "code", "divider"
    QString kind;
    QString text;
    bool checked = false;
    int lineIndex = -1;
};

struct NoteStats {
    int words = 0;
    int characters = 0;
};

} // namespace freesbee::notes
