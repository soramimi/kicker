#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QMessageBox>
#include <QSettings>
#include <QVBoxLayout>
#include "MainWindow.h"
#include "ui_MainWindow.h"
#include "MySettings.h"
#include "pathcat.h"
#include "Options.h"


#include <QTableWidgetItem>
#include <QCloseEvent>
#include "ShellExecuteDialog.h"



struct MainWindow::Private {
	Shortcuts shortcut_items;
	MyApplication *app;
};

MainWindow::MainWindow(MyApplication *a)
	: QMainWindow(0)
	, ui(new Ui::MainWindow)
{
	ui->setupUi(this);
	priv = new Private();
	priv->app = a;
	connect(this, SIGNAL(updateStatusText()), this, SLOT(doUpdateStatusText()));

	tray_icon_menu = new QMenu(this);
	tray_icon_menu->addAction(ui->action_open);
	tray_icon_menu->addAction(ui->action_exit);
	tray_icon = new QSystemTrayIcon(this);
	tray_icon->setIcon(QIcon(":/image/kicker.png"));
	tray_icon->setContextMenu(tray_icon_menu);
	tray_icon->show();

	the_decoywindow = new DecoyWindow();
	the_decoywindow->show();

	shell_execute_dialog = new ShellExecuteDialog();

	ui->label_status->clear();
	ui->radioButton_hide->click();


	if (the_options->getUndefinedShortcutBehavior() == Options::DelegateToTheDefaultShell) {
		ui->radioButton_delegate_to_the_default_shell->click();
	} else {
		ui->radioButton_do_nothing->click();
	}


	if (!loadShortcuts(shortcutItemsFilePath(), priv->shortcut_items)) {
		ui->pushButton_browse->setEnabled(false);
		ui->pushButton_clear->setEnabled(false);
		QMessageBox::warning(this, tr("Shortcuts"),
			tr("Cannot read %1. Editing is disabled to protect the file.").arg(shortcutItemsFilePath()));
	}
	updateShortcutList();
}

MainWindow::~MainWindow()
{
	priv->app->lib.shutdown();
	delete the_decoywindow;
	delete shell_execute_dialog;
	delete priv;
	delete ui;
}

void MainWindow::updateShortcutList()
{
	ui->tableWidget->clear();
	int rows = 26;
	ui->tableWidget->setRowCount(rows);
	ui->tableWidget->setColumnCount(1);
	for (int row = 0; row < rows; row++) {
		QTableWidgetItem *item;
		item = new QTableWidgetItem();
		item->setText(QChar('A' + row));
		ui->tableWidget->setVerticalHeaderItem(row, item);
		item = new QTableWidgetItem();
		item->setText(shortcutName(priv->shortcut_items, 'A' + row));
		ui->tableWidget->setItem(row, 0, item);
		ui->tableWidget->setRowHeight(row, 20);
	}
	ui->tableWidget->resizeColumnsToContents();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
	if (quit_accept) {
		e->accept();
		QCoreApplication::exit(0);
	} else {
		e->ignore();
		hide();
	}
}

void MainWindow::keyPressEvent(QKeyEvent *e)
{
	if (e->key() == Qt::Key_Escape) {
		close();
		e->accept();
	}
}

void MainWindow::setQuitMode(bool f)
{
	quit_accept = f;
}

void MainWindow::on_pushButton_close_clicked()
{
	if (quit_accept) {
		quit_accept = true;
		close();
	} else {
		hide();
	}
}

void MainWindow::on_action_exit_triggered()
{
	quit_accept = true;
	close();
}

void MainWindow::on_action_open_triggered()
{
	show();
}

void MainWindow::on_radioButton_hide_clicked()
{
	setQuitMode(false);
}

void MainWindow::on_radioButton_quit_clicked()
{
	setQuitMode(true);
}

#include "Options.h"

bool MainWindow::findShortcutCommand(int vk, QString *command)
{
	if (vk >= 'A' && vk <= 'Z') {
		std::map<int, ShortcutItem>::const_iterator it = priv->shortcut_items.find(vk);
		if (it != priv->shortcut_items.end() && it->second.key == vk) {
			*command = it->second.command;
			return true;
		}
		if (the_options->getUndefinedShortcutBehavior() == Options::DelegateToTheDefaultShell) {
			return false; // delegate to the default
		}
		return true; // handled
	}
	return false;
}

void MainWindow::setStatusText(QString const &text)
{
	status_text = text;
	emit updateStatusText();
}

void MainWindow::setStatusText(char const *ptr, int len)
{
	if (ptr && len > 0) {
		setStatusText(QString::fromUtf8(ptr, len));
	} else {
		setStatusText(QString());
	}
}

void MainWindow::doUpdateStatusText()
{
	ui->label_status->setText(status_text);
}

#include <QFileDialog>

QString commandName(QString const &path)
{
	int i = path.lastIndexOf('/');
	int j = path.lastIndexOf('\\');
	if (i < j) {
		i = j;
	}
	if (i < 0) {
		i = 0;
	} else {
		i++;
	}
	j = path.lastIndexOf('.');
	if (j < i) j = path.size();
	return path.mid(i, j - i);
}

void MainWindow::on_pushButton_browse_clicked()
{
	int row = ui->tableWidget->currentRow();
	if (row >= 0 && row < 26) {
		// ok
	} else {\
		return;
	}
	QString path = QFileDialog::getOpenFileName(this, qApp->applicationName(), QString(), tr("Executable files (*.exe)") + ";;" + tr("All files (*.*)"));
	if (path.isEmpty()) {
		return;
	}

	ShortcutItem item;
	item.key = 'A' + row;
	item.name = commandName(path);
	item.command = path;
	Shortcuts updated = priv->shortcut_items;
	updated[item.key] = item;

	saveShortcutDefines(updated);
}


void MainWindow::on_pushButton_clear_clicked()
{
	int row = ui->tableWidget->currentRow();
	if (row >= 0 && row < 26) {
		// ok
	} else {\
		return;
	}

	char c = 'A' + row;

	if (!priv->shortcut_items.count(c)) {
		return;
	}

	char tmp[100];
	sprintf(tmp, "Are you sure to clear 'Ctrl+Alt+%c' ?", c);
	if (QMessageBox::warning(this, qApp->applicationName(), tmp, QMessageBox::Ok | QMessageBox::Cancel) != QMessageBox::Ok) {
		return;
	}

	Shortcuts updated = priv->shortcut_items;
	updated.erase(c);

	saveShortcutDefines(updated);
}

QString MainWindow::shortcutItemsFilePath() const
{
	return pathcat(applicationDataDir(), QString("shortcuts.xml"));
}

void MainWindow::saveShortcutDefines(const Shortcuts &updated)
{
	if (!saveShortcuts(shortcutItemsFilePath(), updated)) {
		QMessageBox::warning(this, tr("Shortcuts"),
			tr("Cannot save %1. Changes were discarded.").arg(shortcutItemsFilePath()));
		return;
	}
	priv->shortcut_items = updated;
	updateShortcutList();
}

void MainWindow::on_pushButton_settings_clicked()
{
	// The application uses INI files by default. Read the user's Windows startup list directly.
	QSettings startup(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
		QSettings::NativeFormat);
	const QString key = QStringLiteral("Kicker");
	const QString path = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
	const QString command = QStringLiteral("\"%1\"").arg(path);
	const QVariant previous = startup.value(key);
	if (startup.status() != QSettings::NoError) {
		QMessageBox::warning(this, tr("Settings"), tr("Could not read the startup settings."));
		return;
	}

	QDialog dialog(this);
	dialog.setWindowTitle(tr("Settings"));
	auto layout = new QVBoxLayout(&dialog);
	auto startupBox = new QCheckBox(tr("Start Kicker when I sign in to Windows"), &dialog);
	startupBox->setChecked(previous.isValid());
	layout->addWidget(startupBox);
	if (previous.isValid() && previous.toString().compare(command, Qt::CaseInsensitive) != 0) {
		auto details = new QLabel(&dialog);
		details->setTextFormat(Qt::PlainText);
		details->setWordWrap(true);
		details->setText(tr("A different command is registered as Kicker. Unchecking will remove it.\n%1")
			.arg(previous.toString()));
		layout->addWidget(details);
	}
	auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	layout->addWidget(buttons);

	if (dialog.exec() != QDialog::Accepted) return;
	const bool enable = startupBox->isChecked();
	if (enable == previous.isValid()) return;

	if (startup.value(key) != previous) {
		QMessageBox::warning(this, tr("Settings"), tr("The startup entry changed. Reopen Settings and try again."));
		return;
	}
	if (enable) {
		startup.setValue(key, command);
	} else {
		startup.remove(key);
	}
	startup.sync();
	const auto saved = startup.value(key);
	if (startup.status() != QSettings::NoError || (enable ? saved.toString() != command : saved.isValid())) {
		QMessageBox::warning(this, tr("Settings"), tr("Could not update the startup settings."));
	}
}

void MainWindow::on_radioButton_do_nothing_clicked()
{
	the_options->setUndefinedShortcutBehavior(Options::DoNothing);
	the_options->save();
}

void MainWindow::on_radioButton_delegate_to_the_default_shell_clicked()
{
	the_options->setUndefinedShortcutBehavior(Options::DelegateToTheDefaultShell);
	the_options->save();
}


void MainWindow::on_checkBox_show_scan_code_toggled(bool checked)
{
	priv->app->lib.enableCaptureScanCode(checked);
	if (!checked) {
		setStatusText(0, 0);
	}
}
