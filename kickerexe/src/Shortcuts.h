#pragma once

#include <QString>
#include <map>

struct ShortcutItem {
	char key = 0;
	QString name;
	QString command;
};

using Shortcuts = std::map<int, ShortcutItem>;

bool loadShortcuts(const QString &path, Shortcuts &items);
bool saveShortcuts(const QString &path, const Shortcuts &items);

QString shortcutName(const Shortcuts &items, int key);
