#ifndef MODELGALLERY_H
#define MODELGALLERY_H

#include <QDialog>
#include <QScrollArea>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QThread>
#include <QProcess>
#include <QMutex>
#include <QSet>
#include <QMap>
#include <QDirIterator>

struct ModelEntry {
    QString filePath;
    QString fileName;
    QString thumbnailPath;
    QString category;  // "model" or "gcode"
};

class ThumbnailWorker : public QThread {
    Q_OBJECT
public:
    explicit ThumbnailWorker(QObject *parent = nullptr) : QThread(parent) {}
    void setFiles(const QStringList &files);
    void stop() { m_stop = true; }

signals:
    void thumbnailReady(const QString &filePath);

protected:
    void run() override;

private:
    QStringList m_files;
    bool m_stop = false;
};

class ModelGallery : public QDialog {
    Q_OBJECT
public:
    explicit ModelGallery(QWidget *parent = nullptr);
    ~ModelGallery();

    QString selectedFile() const { return m_selectedFile; }

signals:
    void fileSelected(const QString &filePath);

private slots:
    void scanDirectories();
    void onThumbnailReady(const QString &filePath);
    void onItemClicked(const QString &filePath);
    void filterChanged(const QString &text);
    void categoryChanged(int index);

private:
    void setupUI();
    void populateGrid();
    void generateThumbnail(const QString &filePath);
    QString cachePath(const QString &filePath) const;

    QLineEdit *m_searchBox;
    QComboBox *m_categoryFilter;
    QComboBox *m_printerCombo;
    QPushButton *m_sendBtn;
    QScrollArea *m_scrollArea;
    QWidget *m_gridWidget;
    QGridLayout *m_gridLayout;

    QList<ModelEntry> m_allEntries;
    QList<ModelEntry> m_filteredEntries;
    QString m_selectedFile;
    ThumbnailWorker *m_worker;

    static const int THUMB_SIZE = 180;
    mutable QMutex m_cacheMutex;
};

#endif
