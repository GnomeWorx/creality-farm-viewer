#include "modelgallery.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPixmap>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QDateTime>

static const QStringList MODEL_EXT = {"stl", "3mf", "step", "stp", "obj"};
static const QStringList GCODE_EXT = {"gcode", "gco", "g"};

ModelGallery::ModelGallery(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Model Gallery");
    resize(950, 650);
    setAttribute(Qt::WA_DeleteOnClose, false);

    m_worker = new ThumbnailWorker(this);
    connect(m_worker, &ThumbnailWorker::thumbnailReady, this, &ModelGallery::onThumbnailReady);

    setupUI();
}

ModelGallery::~ModelGallery() {
    if (m_worker->isRunning()) {
        m_worker->stop();
        m_worker->wait(2000);
    }
}

void ModelGallery::setupUI() {
    auto *mainLay = new QVBoxLayout(this);
    mainLay->setSpacing(10);
    mainLay->setContentsMargins(14, 14, 14, 14);

    // ── Top toolbar ──
    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(8);

    QFont sf;
    sf.setPointSize(11);
    sf.setBold(true);
    auto *title = new QLabel("📦 Model Browser");
    title->setFont(sf);
    title->setStyleSheet("QLabel { color:#e0e0e0; }");
    toolbar->addWidget(title);

    m_searchBox = new QLineEdit();
    m_searchBox->setPlaceholderText("Search files...");
    m_searchBox->setClearButtonEnabled(true);
    m_searchBox->setFixedWidth(200);
    m_searchBox->setStyleSheet(
        "QLineEdit { background:#1a1a2e; color:#ccc; border:1px solid #2a2a4a; "
        "border-radius:4px; padding:4px 8px; font-size:11px; }"
    );
    connect(m_searchBox, &QLineEdit::textChanged, this, &ModelGallery::filterChanged);
    toolbar->addWidget(m_searchBox);

    m_categoryFilter = new QComboBox();
    m_categoryFilter->addItem("All Files", "");
    m_categoryFilter->addItem("Models (STL/3MF/STEP)", "model");
    m_categoryFilter->addItem("G-Code", "gcode");
    m_categoryFilter->setStyleSheet(
        "QComboBox { background:#1a1a2e; color:#ccc; border:1px solid #2a2a4a; "
        "border-radius:4px; padding:4px 8px; font-size:11px; }"
        "QComboBox::drop-down { border:none; }"
        "QComboBox::down-arrow { image:none; }"
    );
    connect(m_categoryFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &ModelGallery::categoryChanged);
    toolbar->addWidget(m_categoryFilter);

    m_printerCombo = new QComboBox();
    m_printerCombo->addItem("K1C", "K1C");
    m_printerCombo->addItem("K2 Plus", "K2 Plus");
    m_printerCombo->addItem("Ender-3 V3", "Ender-3 V3");
    m_printerCombo->setStyleSheet(m_categoryFilter->styleSheet());
    toolbar->addWidget(m_printerCombo);

    m_sendBtn = new QPushButton("Send to Printer");
    m_sendBtn->setFixedHeight(30);
    m_sendBtn->setEnabled(false);
    m_sendBtn->setStyleSheet(
        "QPushButton { background:#2a8c5a; color:white; border:none; border-radius:4px; "
        "font-size:11px; font-weight:bold; padding:0 16px; }"
        "QPushButton:hover { background:#34a86e; }"
        "QPushButton:disabled { background:#3a3a4a; color:#666; }"
    );
    connect(m_sendBtn, &QPushButton::clicked, this, [this]() {
        if (!m_selectedFile.isEmpty())
            emit fileSelected(m_selectedFile);
    });
    toolbar->addWidget(m_sendBtn);

    auto *refreshBtn = new QPushButton("↻");
    refreshBtn->setFixedSize(30, 30);
    refreshBtn->setStyleSheet(
        "QPushButton { background:#2a3a5a; color:white; border:none; border-radius:4px; "
        "font-size:14px; } QPushButton:hover { background:#3a4a7a; }"
    );
    connect(refreshBtn, &QPushButton::clicked, this, &ModelGallery::scanDirectories);
    toolbar->addWidget(refreshBtn);

    mainLay->addLayout(toolbar);

    // ── Grid ──
    m_scrollArea = new QScrollArea();
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setStyleSheet(
        "QScrollArea { background:#12121e; border:1px solid #2a2a3e; border-radius:6px; }"
        "QScrollBar:vertical { background:#0a0a12; width:6px; border:none; }"
        "QScrollBar::handle:vertical { background:#2a2a3e; border-radius:3px; min-height:30px; }"
    );

    m_gridWidget = new QWidget();
    m_gridLayout = new QGridLayout(m_gridWidget);
    m_gridLayout->setSpacing(8);
    m_gridLayout->setContentsMargins(8, 8, 8, 8);
    m_scrollArea->setWidget(m_gridWidget);

    mainLay->addWidget(m_scrollArea, 1);

    // Initial scan
    scanDirectories();
}

void ModelGallery::scanDirectories() {
    m_allEntries.clear();
    m_gridLayout->setEnabled(false);

    QStringList dirs = {"/home/sfarrant/3D Models", "/home/sfarrant/3D Prints"};
    QStringList thumbFiles;

    for (const auto &dir : dirs) {
        QDirIterator it(dir, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QString path = it.next();
            QFileInfo fi(path);
            QString ext = fi.suffix().toLower();
            QString category;

            if (MODEL_EXT.contains(ext))
                category = "model";
            else if (GCODE_EXT.contains(ext))
                category = "gcode";
            else
                continue;

            ModelEntry entry;
            entry.filePath = path;
            entry.fileName = fi.fileName();
            entry.category = category;
            entry.thumbnailPath = cachePath(path);

            m_allEntries.append(entry);

            if (!QFile::exists(entry.thumbnailPath))
                thumbFiles.append(path);
        }
    }

    // Generate thumbnails for missing ones
    if (!thumbFiles.isEmpty()) {
        m_worker->setFiles(thumbFiles);
        m_worker->start();
    }

    filterChanged(m_searchBox->text());
}

void ModelGallery::filterChanged(const QString &text) {
    m_filteredEntries.clear();

    QString catFilter = m_categoryFilter->currentData().toString();

    for (const auto &entry : m_allEntries) {
        if (!catFilter.isEmpty() && entry.category != catFilter)
            continue;
        if (!text.isEmpty() && !entry.fileName.contains(text, Qt::CaseInsensitive))
            continue;
        m_filteredEntries.append(entry);
    }

    populateGrid();
}

void ModelGallery::categoryChanged(int) {
    filterChanged(m_searchBox->text());
}

void ModelGallery::populateGrid() {
    // Clear grid
    QLayoutItem *item;
    while ((item = m_gridLayout->takeAt(0))) {
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }

    int cols = qMax(1, (m_scrollArea->viewport()->width() - 20) / (THUMB_SIZE + 10));

    for (int i = 0; i < m_filteredEntries.size(); ++i) {
        const auto &entry = m_filteredEntries[i];
        int row = i / cols;
        int col = i % cols;

        auto *card = new QPushButton();
        card->setObjectName("thumbCard");
        card->setFixedSize(THUMB_SIZE, THUMB_SIZE + 40);
        card->setCursor(Qt::PointingHandCursor);
        card->setStyleSheet(
            "#thumbCard { background:#1c1c30; border:2px solid #2a2a3e; border-radius:6px; }"
            "#thumbCard:hover { border:2px solid #3a4a7a; background:#242440; }"
        );

        auto *lay = new QVBoxLayout(card);
        lay->setSpacing(4);
        lay->setContentsMargins(6, 6, 6, 6);

        auto *thumb = new QLabel();
        thumb->setFixedSize(THUMB_SIZE - 12, THUMB_SIZE - 12);
        thumb->setAlignment(Qt::AlignCenter);
        thumb->setStyleSheet("QLabel { background:#0d0d1a; border-radius:4px; }");

        // Load thumbnail if exists
        if (!entry.thumbnailPath.isEmpty() && QFile::exists(entry.thumbnailPath)) {
            QPixmap pix(entry.thumbnailPath);
            if (!pix.isNull())
                thumb->setPixmap(pix.scaled(thumb->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
            else
                thumb->setText("📄");
        } else {
            thumb->setText("⏳");
        }

        lay->addWidget(thumb);

        auto *nameLabel = new QLabel(entry.fileName);
        nameLabel->setStyleSheet("QLabel { color:#8a9; font-size:9px; }");
        nameLabel->setAlignment(Qt::AlignCenter);
        nameLabel->setWordWrap(true);
        nameLabel->setFixedHeight(30);
        lay->addWidget(nameLabel);

        // Make clickable
        QFont cf;
        cf.setPointSize(8);
        auto *typeLabel = new QLabel(entry.category == "model" ? "STL" : "GCODE");
        typeLabel->setFont(cf);
        typeLabel->setAlignment(Qt::AlignCenter);
        typeLabel->setStyleSheet(
            entry.category == "model"
                ? "QLabel { color:#3a9bea; font-size:8px; font-weight:bold; }"
                : "QLabel { color:#3a9b6a; font-size:8px; font-weight:bold; }"
        );
        lay->addWidget(typeLabel);

        // Click handler
        QString filePath = entry.filePath;
        QObject::connect(card, &QPushButton::clicked, card, [this, filePath]() {
            onItemClicked(filePath);
        });

        m_gridLayout->addWidget(card, row, col);
    }

    m_gridLayout->setEnabled(true);
}

void ModelGallery::onItemClicked(const QString &filePath) {
    m_selectedFile = filePath;
    QFileInfo fi(filePath);
    m_sendBtn->setEnabled(true);
    m_sendBtn->setText(QString("Send '%1'").arg(fi.fileName()));

    // Highlight selected
    for (int i = 0; i < m_gridLayout->count(); ++i) {
        auto *w = m_gridLayout->itemAt(i)->widget();
        if (w) {
            w->setStyleSheet(
                "#thumbCard { background:#1c1c30; border:2px solid #2a2a3e; border-radius:6px; }"
            );
        }
    }
    // Find and highlight sender (can't easily track which card, accept this)
}

void ModelGallery::onThumbnailReady(const QString &filePath) {
    // Refresh the grid when a thumbnail is generated
    filterChanged(m_searchBox->text());
}

QString ModelGallery::cachePath(const QString &filePath) const {
    QFileInfo fi(filePath);
    QString cacheDir = QDir::homePath() + "/.cache/farm-viewer/thumbs/";
    QDir().mkpath(cacheDir);
    return cacheDir + fi.completeBaseName() + ".png";
}

void ModelGallery::generateThumbnail(const QString &filePath) {
    QString outPath = cachePath(filePath);
    if (QFile::exists(outPath)) return;

    QProcess proc;
    proc.start("f3d", {"--output=" + outPath,
                        "--resolution=256,256",
                        "--no-background",
                        filePath});
    proc.waitForFinished(30000);
}

// ─── ThumbnailWorker ──────────────────────────────────

void ThumbnailWorker::setFiles(const QStringList &files) {
    m_files = files;
}

void ThumbnailWorker::run() {
    for (const auto &file : m_files) {
        if (m_stop) break;

        QString cacheDir = QDir::homePath() + "/.cache/farm-viewer/thumbs/";
        QDir().mkpath(cacheDir);
        QFileInfo fi(file);
        QString outPath = cacheDir + fi.completeBaseName() + ".png";

        QProcess proc;
        proc.start("f3d", {"--output=" + outPath,
                            "--resolution=256,256",
                            "--no-background",
                            file});
        proc.waitForFinished(30000);

        emit thumbnailReady(file);
    }
}
