#include "Shortcuts.h"
#include <QFile>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

// readNextStartElement() silently skips text between child elements.
static bool nextChild(QXmlStreamReader &reader)
{
	while (!reader.atEnd()) {
		reader.readNext();
		if (reader.isStartElement()) return true;
		if (reader.isEndElement()) return false;
		if ((reader.isCharacters() && !reader.isWhitespace()) || reader.isEntityReference()) {
			reader.raiseError(QStringLiteral("Unexpected text in shortcuts"));
			return false;
		}
	}
	return false;
}

bool loadShortcuts(const QString &path, Shortcuts &items)
{
	QFile file(path);
	if (!file.exists()) {
		items.clear();
		return true;
	}
	if (!file.open(QIODevice::ReadOnly)) return false;

	Shortcuts parsed;
	QXmlStreamReader reader(&file);
	if (!reader.readNextStartElement() || reader.name() != u"items") return false;
	while (nextChild(reader)) {
		if (reader.name() != u"item") return false;
		QString key = reader.attributes().value("key").toString().toUpper();
		if (key.size() != 1 || key[0] < 'A' || key[0] > 'Z') return false;
		ShortcutItem item;
		item.key = key[0].toLatin1();
		bool hasName = false;
		bool hasCommand = false;
		while (nextChild(reader)) {
			if (!hasName && reader.name() == u"name") {
				hasName = true;
				item.name = reader.readElementText();
			} else if (!hasCommand && reader.name() == u"command") {
				hasCommand = true;
				item.command = reader.readElementText();
			} else {
				return false;
			}
		}
		if (item.command.trimmed().isEmpty() || !parsed.emplace(item.key, item).second) return false;
	}
	// Detect trailing data and errors after the root element.
	while (!reader.atEnd()) reader.readNext();
	if (reader.hasError() || file.error() != QFile::NoError) return false;
	items.swap(parsed);
	return true;
}

bool saveShortcuts(const QString &path, const Shortcuts &items)
{
	for (const auto &entry : items) {
		const auto &item = entry.second;
		if (item.key < 'A' || item.key > 'Z' || item.key != entry.first || item.command.trimmed().isEmpty())
			return false;
	}

	QSaveFile file(path);
	if (!file.open(QIODevice::WriteOnly)) return false;
	QXmlStreamWriter writer(&file);
	writer.setAutoFormatting(true);
	writer.writeStartDocument();
	writer.writeStartElement("items");
	for (const auto &entry : items) {
		const auto &item = entry.second;
		writer.writeStartElement("item");
		writer.writeAttribute("key", QString(QChar(item.key)));
		writer.writeTextElement("name", item.name);
		writer.writeTextElement("command", item.command);
		writer.writeEndElement();
	}
	writer.writeEndElement();
	writer.writeEndDocument();
	return !writer.hasError() && file.commit();
}

QString shortcutName(const Shortcuts &items, int key)
{
	auto it = items.find(key);
	return it == items.end() ? QString() : it->second.name;
}
