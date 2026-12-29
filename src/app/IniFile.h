#pragma once
// The game's config.ini, edited in place: comments, unknown keys and the order
// of everything survive, as the game's own writer (ConfigFile.cpp) keeps them.

#include <QString>
#include <QStringList>

class IniFile {
public:
    explicit IniFile(const QString& path = QString()) : m_path(path) { load(); }

    void setPath(const QString& path) {
        m_path = path;
        load();
    }
    bool exists() const { return m_exists; }
    void load();
    bool save() const;

    QString value(const QString& section, const QString& key, const QString& fallback = {}) const;
    void setValue(const QString& section, const QString& key, const QString& value);

private:
    int find(const QString& section, const QString& key, int* sectionEnd) const;

    QString m_path;
    QStringList m_lines;
    bool m_exists = false;
};
