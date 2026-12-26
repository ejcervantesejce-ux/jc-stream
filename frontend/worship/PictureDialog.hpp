#pragma once

#include <QDialog>
#include <QFileSystemWatcher>
#include <QTimer>

class QLabel;
class QListWidget;
class QPushButton;

namespace JCStream {

/** The folder where the person keeps pictures and logos. Chooses one of them. */
class PictureDialog : public QDialog {
	Q_OBJECT

	QString folder;
	QFileSystemWatcher watcher;
	/** Loads the thumbnails little by little, because the folder can have hundreds of photos. */
	QTimer loader;
	int nextThumbnail = 0;

	QLabel *folderName;
	QListWidget *list;
	QPushButton *use;

	void SetFolder(const QString &path);
	void Refresh(const QString &selected);
	void LoadThumbnail();

	void Upload();
	void ChangeFolder();

public:
	PictureDialog(QWidget *parent, const QString &current);

	QString Selected() const;
};

} // namespace JCStream
