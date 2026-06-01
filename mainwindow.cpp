#include "mainwindow.h"
#include "printerdetail.h"
#include "modelgallery.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QApplication>
#include <QJsonArray>
#include <QUrl>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QFont>
#include <QJsonValue>
#include <QMessageBox>
#include <QFileDialog>
#include <QProcess>
#include <QHttpMultiPart>
#include <QFile>
#include <QFileInfo>

static const QString STATUS_URL = "http://%1:%2/printer/objects/query?extruder&heater_bed&print_stats&display_status";

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Creality Print Farm");
    setMinimumSize(1300, 680);

    m_central = new QWidget(this);
    auto *mainLayout = new QVBoxLayout(m_central);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(12, 12, 12, 12);

    // ── Top bar: title + farm summary ──
    auto *topBar = new QHBoxLayout();
    auto *titleLabel = new QLabel("🖨️ Print Farm");
    QFont tf = titleLabel->font();
    tf.setPointSize(16);
    tf.setBold(true);
    titleLabel->setFont(tf);
    titleLabel->setStyleSheet("QLabel { color:#eee; }");
    topBar->addWidget(titleLabel);

    m_summaryLabel = new QLabel("Loading...");
    m_summaryLabel->setStyleSheet("QLabel { color:#888; font-size:12px; padding-left:16px; }");
    topBar->addWidget(m_summaryLabel);
    topBar->addStretch();
    mainLayout->addLayout(topBar);

    // ── Cards container ──
    m_cardsContainer = new QWidget();
    m_cardsLayout = new QHBoxLayout(m_cardsContainer);
    m_cardsLayout->setSpacing(12);
    m_cardsLayout->setContentsMargins(0, 0, 0, 0);

    // Add printer cards
    PrinterStatus k1c;
    k1c.name = "K1C";
    k1c.ip = "192.168.1.39";
    k1c.port = 7125;
    k1c.cameraUrl = "http://192.168.1.39:8080/?action=stream";
    addPrinterCard(k1c);

    PrinterStatus k2;
    k2.name = "K2 Plus";
    k2.ip = "192.168.1.155";
    k2.port = 7125;
    k2.cameraUrl = "http://192.168.1.155:8081/?action=stream";
    addPrinterCard(k2);

    PrinterStatus e3;
    e3.name = "Ender-3 V3";
    e3.ip = "192.168.1.131";
    e3.port = 7125;
    e3.cameraUrl = "http://192.168.1.131:8080/?action=stream";
    addPrinterCard(e3);

    m_cardsLayout->addStretch();

    // Wrap in scroll area
    auto *scrollArea = new QScrollArea();
    scrollArea->setWidget(m_cardsContainer);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setStyleSheet("QScrollArea { background:transparent; }");
    mainLayout->addWidget(scrollArea, 1);

    setCentralWidget(m_central);

    // Start camera feeds
    for (auto *card : m_cards) {
        auto *webcam = card->findChild<WebcamWidget*>();
        if (webcam) webcam->start();
    }

    // Network
    m_nam = new QNetworkAccessManager(this);

    // Poll timer
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::pollStatus);
    m_timer->start(3000);

    // Style
    setupStyleSheet();
    pollStatus();
}

void MainWindow::setupStyleSheet() {
    setStyleSheet(
        "QMainWindow { background:#1a1a2e; }"
        "QWidget { background:#1a1a2e; color:#ccc; }"
        "QScrollBar:horizontal { background:#0a0a12; height:6px; border:none; }"
        "QScrollBar::handle:horizontal { background:#2a2a3e; border-radius:3px; min-width:30px; }"
        "QScrollBar::handle:horizontal:hover { background:#3a3a4e; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width:0; }"
        "#printerCard { background:#24243d; border:1px solid #2e2e4a; border-radius:8px; }"
        "#printerCard:hover { background:#2e2e4a; }"
        "#printerName { color:#e0e0e0; }"
    );
}

void MainWindow::addPrinterCard(const PrinterStatus &initial) {
    auto *card = new PrinterCard(initial, this);
    connect(card, &PrinterCard::clicked, this, &MainWindow::onCardClicked);
    connect(card, &PrinterCard::actionTriggered, this, &MainWindow::onActionTriggered);
    connect(card, &PrinterCard::sendFileClicked, this, &MainWindow::onSendFileClicked);
    m_cardsLayout->addWidget(card);
    m_cards[initial.name] = card;
    m_statuses[initial.name] = initial;
}

void MainWindow::pollStatus() {
    for (auto *card : m_cards) {
        QString url = STATUS_URL.arg(card->ip()).arg(card->port());
        QNetworkRequest req{QUrl(url)};
        req.setTransferTimeout(5000);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this,
                [this, reply, name = card->printerName()]() { onStatusReply(reply, name); });
    }
}

void MainWindow::onStatusReply(QNetworkReply *reply, const QString &printerName) {
    reply->deleteLater();
    PrinterCard *card = m_cards.value(printerName);
    if (!card) return;

    PrinterStatus s;
    s.name = printerName;
    s.ip = card->ip();
    s.port = card->port();
    s.cameraUrl = card->cameraUrl();

    if (reply->error() != QNetworkReply::NoError) {
        s.state = "offline";
        s.online = false;
        card->updateStatus(s);
        m_statuses[printerName] = s;
        updateFarmSummary();
        return;
    }

    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isObject()) {
        s.state = "error";
        card->updateStatus(s);
        m_statuses[printerName] = s;
        updateFarmSummary();
        return;
    }

    QJsonObject root = doc.object()["result"].toObject()["status"].toObject();

    QJsonObject extruder = root["extruder"].toObject();
    s.nozzleTemp = extruder["temperature"].toDouble();
    s.nozzleTarget = extruder["target"].toDouble();

    QJsonObject bed = root["heater_bed"].toObject();
    s.bedTemp = bed["temperature"].toDouble();
    s.bedTarget = bed["target"].toDouble();

    QJsonObject ps = root["print_stats"].toObject();
    s.state = ps["state"].toString();
    s.filename = ps["filename"].toString();
    s.filamentUsed = ps["filament_used"].toDouble();
    s.totalDuration = ps["total_duration"].toDouble();
    s.printDuration = ps["print_duration"].toDouble();

    QJsonObject ds = root["display_status"].toObject();
    s.progress = ds["progress"].toDouble();
    s.online = true;

    card->updateStatus(s);
    m_statuses[printerName] = s;
    updateFarmSummary();
}

void MainWindow::onCardClicked(const QString &name) {
    auto it = m_statuses.find(name);
    if (it == m_statuses.end()) return;

    auto *card = m_cards.value(name);
    if (!card) return;

    auto *dialog = new PrinterDetailDialog(it.value(), card->cameraUrl(), this);
    connect(dialog, &PrinterDetailDialog::actionTriggered, this, &MainWindow::onActionTriggered);

    // Keep detail updated with status polls
    connect(m_timer, &QTimer::timeout, dialog, [dialog, this, name]() {
        auto it = m_statuses.find(name);
        if (it != m_statuses.end())
            dialog->updateStatus(it.value());
    });

    dialog->setModal(false);
    dialog->show();
}

void MainWindow::onActionTriggered(const QString &printerName, const QString &action) {
    auto it = m_statuses.find(printerName);
    if (it == m_statuses.end()) return;

    const PrinterStatus &s = it.value();
    QString url;
    QByteArray body;

    if (action == "pause") {
        url = QString("http://%1:%2/printer/print/pause").arg(s.ip).arg(s.port);
        QNetworkRequest req{QUrl(url)};
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_nam->post(req, QByteArray("{}"));
    } else if (action == "resume") {
        url = QString("http://%1:%2/printer/print/resume").arg(s.ip).arg(s.port);
        QNetworkRequest req{QUrl(url)};
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_nam->post(req, QByteArray("{}"));
    } else if (action == "cancel") {
        url = QString("http://%1:%2/printer/print/cancel").arg(s.ip).arg(s.port);
        QNetworkRequest req{QUrl(url)};
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_nam->post(req, QByteArray("{}"));
    }
}

void MainWindow::onSendFileClicked(const QString &printerName) {
    auto *gallery = new ModelGallery(this);
    connect(gallery, &ModelGallery::fileSelected, this, [this, gallery, printerName](const QString &filePath) {
        gallery->accept();
        // Find printer status for the selected printer (from gallery's combo)
        // Get the target printer from the gallery
        // Actually the gallery already has the printer combo, so we need to get it
        QString targetPrinter = printerName; // Use the card's printer as default
        
        // Now handle the print flow
        QFileInfo fi(filePath);
        QString ext = fi.suffix().toLower();
        QString gcodePath;

        if (ext == "stl" || ext == "3mf" || ext == "step" || ext == "stp") {
            statusBar()->showMessage(QString("Slicing %1...").arg(fi.fileName()), 0);
            gcodePath = QDir::tempPath() + "/" + fi.completeBaseName() + ".gcode";
            QProcess proc;
            proc.start("orca-slicer", {"--slice", filePath, "--output", gcodePath});
            if (!proc.waitForFinished(300000)) {
                proc.kill();
                statusBar()->showMessage("Slicing timed out", 3000);
                return;
            }
            if (proc.exitCode() != 0) {
                statusBar()->showMessage("Slicing failed", 3000);
                return;
            }
            statusBar()->showMessage("Slicing complete, uploading...", 0);
        } else if (ext == "gcode") {
            gcodePath = filePath;
        } else {
            statusBar()->showMessage("Unsupported file type", 3000);
            return;
        }

        // Upload + print
        auto it = m_statuses.find(targetPrinter);
        if (it == m_statuses.end()) return;
        const PrinterStatus &s = it.value();

        QFile *file = new QFile(gcodePath);
        if (!file->open(QIODevice::ReadOnly)) {
            statusBar()->showMessage("Failed to open file", 3000);
            delete file;
            return;
        }

        QHttpMultiPart *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
        QHttpPart filePart;
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
            QString("form-data; name=\"file\"; filename=\"%1\"").arg(fi.fileName()));
        filePart.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
        filePart.setBodyDevice(file);
        file->setParent(multiPart);
        multiPart->append(filePart);

        QString uploadUrl = QString("http://%1:%2/server/files/upload").arg(s.ip).arg(s.port);
        QNetworkRequest req{QUrl(uploadUrl)};
        req.setTransferTimeout(120000);

        QNetworkReply *reply = m_nam->post(req, multiPart);
        multiPart->setParent(reply);
        connect(reply, &QNetworkReply::finished, this, [this, reply, fi, s]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                statusBar()->showMessage(QString("Upload failed: %1").arg(reply->errorString()), 3000);
                return;
            }
            statusBar()->showMessage("Upload complete, starting print...", 0);
            QString startUrl = QString("http://%1:%2/printer/print/start").arg(s.ip).arg(s.port);
            QJsonObject body;
            body["filename"] = fi.fileName();
            QNetworkRequest startReq{QUrl(startUrl)};
            startReq.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
            QNetworkReply *startReply = m_nam->post(startReq,
                QJsonDocument(body).toJson(QJsonDocument::Compact));
            connect(startReply, &QNetworkReply::finished, this, [this, startReply, fi]() {
                startReply->deleteLater();
                if (startReply->error() == QNetworkReply::NoError)
                    statusBar()->showMessage(QString("Printing %1").arg(fi.fileName()), 5000);
                else
                    statusBar()->showMessage(QString("Print start failed: %1").arg(startReply->errorString()), 3000);
            });
        });
    });
    gallery->setModal(false);
    gallery->show();
}

void MainWindow::updateFarmSummary() {
    int total = m_statuses.size();
    int printing = 0, paused = 0, idle = 0, offline = 0;
    for (auto &s : m_statuses) {
        if (!s.online) { offline++; continue; }
        if (s.state == "printing") printing++;
        else if (s.state == "paused") paused++;
        else idle++;
    }
    QString summary = QString("%1 printers  ·  %2 printing  ·  %3 paused  ·  %4 idle  ·  %5 offline")
                          .arg(total).arg(printing).arg(paused).arg(idle).arg(offline);
    m_summaryLabel->setText(summary);
}
