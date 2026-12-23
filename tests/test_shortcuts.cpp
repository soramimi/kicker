#include "Shortcuts.h"
#include <QFile>
#include <QTemporaryDir>
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (false)

int main()
{
	QTemporaryDir dir;
	CHECK(dir.isValid());
	const auto path = dir.filePath("shortcuts.xml");
	Shortcuts items;
	CHECK(loadShortcuts(path, items) && items.empty());
	items['Z'] = {'Z', QStringLiteral("日本語 & Z"), "C:/Z.exe"};
	CHECK(saveShortcuts(path, items));
	Shortcuts loaded;
	CHECK(loadShortcuts(path, loaded));
	CHECK(loaded.size() == 1 && loaded.at('Z').name == items.at('Z').name);
	CHECK(loaded.at('Z').command == items.at('Z').command);
	CHECK(!saveShortcuts(dir.path(), items));
	Shortcuts invalid = items;
	invalid.at('Z').command = "  ";
	CHECK(!saveShortcuts(path, invalid));
	CHECK(loadShortcuts(path, loaded) && loaded.at('Z').command == items.at('Z').command);
	QFile original(path);
	CHECK(original.setPermissions(QFile::ReadOwner));
	CHECK(!saveShortcuts(path, Shortcuts{}));
	CHECK(loadShortcuts(path, loaded) && loaded.size() == 1);
	CHECK(original.setPermissions(QFile::ReadOwner | QFile::WriteOwner));
	for (const QByteArray &xml : {QByteArray("<wrong/>"), QByteArray("<items/>oops"),
			QByteArray("<items><item key='A'><command>a</command></item><item key='B'>"),
			QByteArray("<items>bad data</items>"),
			QByteArray("<items><item key='A'/></items>"),
			QByteArray("<items><item key='A'><command>  </command></item></items>"),
			QByteArray("<items><item key='A'>text<command>a</command></item></items>"),
			QByteArray("<items><item key='A'><command/><command>b</command></item></items>"),
			QByteArray("<items><item key='A'><command>a</command><command>b</command></item></items>"),
			QByteArray("<items><item key='A'><name/><name>b</name><command>c</command></item></items>")}) {
		QFile file(path);
		CHECK(file.open(QIODevice::WriteOnly));
		CHECK(file.write(xml) == xml.size());
		file.close();
		CHECK(!loadShortcuts(path, loaded));
		CHECK(loaded.size() == 1 && loaded.at('Z').command == items.at('Z').command);
		CHECK(file.open(QIODevice::ReadOnly) && file.readAll() == xml);
	}
	for (int pass = 0; pass < 3; ++pass) {
		for (int key = 'A'; key <= 'Z'; ++key) {
			CHECK(shortcutName(loaded, key) == (key == 'Z' ? items.at('Z').name : QString()));
		}
		CHECK(loaded.size() == 1);
	}
	loaded.erase('Z');
	CHECK(shortcutName(loaded, 'Z').isEmpty() && loaded.empty());
	CHECK(saveShortcuts(path, loaded));
	CHECK(loadShortcuts(path, loaded) && loaded.empty());

	QFile legacy(path);
	const QByteArray xml = "<items> <!-- comment --> <item key='a'><command>abc</command></item></items>";
	CHECK(legacy.open(QIODevice::WriteOnly) && legacy.write(xml) == xml.size());
	legacy.close();
	CHECK(loadShortcuts(path, loaded) && loaded.size() == 1 && loaded.at('A').command == "abc");
	return EXIT_SUCCESS;
}
