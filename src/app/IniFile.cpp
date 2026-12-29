#include "IniFile.h"

#include <QFile>
#include <QSaveFile>

void IniFile::load() {
    m_lines.clear();
    QFile f(m_path);
    m_exists = !m_path.isEmpty() && f.open(QIODevice::ReadOnly);
    if (!m_exists) return;
    m_lines = QString::fromUtf8(f.readAll()).split('\n');
    for (QString& l : m_lines)
        if (l.endsWith('\r')) l.chop(1);
    while (!m_lines.isEmpty() && m_lines.last().isEmpty()) m_lines.removeLast();
}

bool IniFile::save() const {
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write((m_lines.join('\n') + '\n').toUtf8());
    return f.commit();
}

// The key's line, -1 without one; `sectionEnd` gets where it would be added
// (-1 when the file has no such section).
int IniFile::find(const QString& section, const QString& key, int* sectionEnd) const {
    bool inside = false;
    if (sectionEnd) *sectionEnd = -1;
    for (int i = 0; i < m_lines.size(); ++i) {
        const QString l = m_lines[i].trimmed();
        if (l.startsWith('[')) {
            inside = l == '[' + section + ']';
            if (inside && sectionEnd) *sectionEnd = i + 1;
            continue;
        }
        if (!inside || l.isEmpty()) continue;
        if (sectionEnd) *sectionEnd = i + 1;
        if (l.startsWith(';') || l.startsWith('#')) continue;
        const int eq = l.indexOf('=');
        if (eq > 0 && l.left(eq).trimmed() == key) return i;
    }
    return -1;
}

QString IniFile::value(const QString& section, const QString& key, const QString& fallback) const {
    const int i = find(section, key, nullptr);
    if (i < 0) return fallback;
    return m_lines[i].mid(m_lines[i].indexOf('=') + 1).trimmed();
}

void IniFile::setValue(const QString& section, const QString& key, const QString& value) {
    int end = -1;
    const int i = find(section, key, &end);
    const QString line = key + '=' + value;
    if (i >= 0) {
        m_lines[i] = line;
    } else if (end >= 0) {
        m_lines.insert(end, line);
    } else {
        if (!m_lines.isEmpty()) m_lines << QString();
        m_lines << '[' + section + ']' << line;
    }
}
