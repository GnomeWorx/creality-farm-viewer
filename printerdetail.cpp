#include "printerdetail.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QScrollArea>
#include <QFont>
#include <QDateTime>
#include <QUrl>
#include <QJsonDocument>
#include <QJsonObject>

PrinterDetailDialog::PrinterDetailDialog(const PrinterStatus &status,
                                          const QString &cameraUrl,
                                          QWidget *parent)
    : QDialog(parent), m_status(status), m_cameraUrl(cameraUrl)
{
    setWindowTitle(status.name + " - Detail View");
    resize(900, 700);
    setAttribute(Qt::WA_DeleteOnClose, false);

    m_nam = new QNetworkAccessManager(this);
    setupUI();
    updateStatus(status);
}

void PrinterDetailDialog::setupUI() {
    auto *mainLay = new QVBoxLayout(this);
    mainLay->setSpacing(10);
    mainLay->setContentsMargins(16, 16, 16, 16);

    // ── Header ──
    auto *header = new QHBoxLayout();
    m_nameLabel = new QLabel();
    QFont nf = m_nameLabel->font();
    nf.setPointSize(20);
    nf.setBold(true);
    m_nameLabel->setFont(nf);
    header->addWidget(m_nameLabel);

    m_stateLabel = new QLabel();
    QFont sf = m_stateLabel->font();
    sf.setPointSize(12);
    sf.setBold(true);
    m_stateLabel->setFont(sf);
    m_stateLabel->setFixedHeight(28);
    header->addWidget(m_stateLabel);
    header->addStretch();
    mainLay->addLayout(header);

    // ── Content: left = camera, right = stats ──
    auto *content = new QHBoxLayout();
    content->setSpacing(16);

    // Left: Camera
    auto *camGroup = new QGroupBox("Camera");
    auto *camLay = new QVBoxLayout(camGroup);
    m_webcam = new WebcamWidget(m_cameraUrl, this);
    m_webcam->setMinimumSize(480, 360);
    camLay->addWidget(m_webcam);
    content->addWidget(camGroup);

    // Right: Stats panel
    auto *statsPanel = new QVBoxLayout();
    statsPanel->setSpacing(8);

    auto *statsGroup = new QGroupBox("Print Status");
    auto *statsLay = new QVBoxLayout(statsGroup);
    statsLay->setSpacing(6);

    auto addStat = [&](const QString &label, QLabel *&valueLabel) {
        auto *row = new QHBoxLayout();
        auto *lbl = new QLabel(label);
        lbl->setStyleSheet("QLabel { color:#888; font-size:12px; min-width:100px; }");
        valueLabel = new QLabel("--");
        valueLabel->setStyleSheet("QLabel { color:#eee; font-size:13px; font-weight:bold; }");
        row->addWidget(lbl);
        row->addWidget(valueLabel, 1);
        statsLay->addLayout(row);
    };

    addStat("Nozzle", m_nozzleLabel);
    addStat("Bed", m_bedLabel);
    addStat("File", m_fileLabel);
    addStat("Filament", m_filamentLabel);
    addStat("Duration", m_durationLabel);
    statsPanel->addWidget(statsGroup);

    // Progress bar
    m_progress = new QProgressBar();
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setFixedHeight(24);
    m_progress->setStyleSheet(
        "QProgressBar { background:#0d0d1a; border:1px solid #2a2a4a; border-radius:4px; "
        "text-align:center; color:#ccc; font-size:11px; }"
        "QProgressBar::chunk { background:qlineargradient(x1:0,y1:0,x2:1,y2:0, "
        "stop:0 #00cc66, stop:1 #00ff88); border-radius:3px; }"
    );
    statsPanel->addWidget(m_progress);

    // Action buttons
    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);

    auto makeBtn = [](const QString &text, const QColor &bg) {
        auto *btn = new QPushButton(text);
        btn->setFixedHeight(34);
        btn->setStyleSheet(
            QString("QPushButton { background:%1; color:white; border:none; border-radius:5px; "
                    "font-size:12px; font-weight:bold; padding:0 20px; } "
                    "QPushButton:hover { background:%2; }")
                .arg(bg.name()).arg(bg.lighter(120).name())
        );
        return btn;
    };

    m_pauseBtn = makeBtn("⏸ Pause", QColor(0xe6, 0x8a, 0x00));
    m_resumeBtn = makeBtn("▶ Resume", QColor(0x27, 0xae, 0x60));
    m_cancelBtn = makeBtn("⏹ Cancel", QColor(0xc0, 0x39, 0x2b));

    connect(m_pauseBtn, &QPushButton::clicked, this, [this]() { onActionClick("pause"); });
    connect(m_resumeBtn, &QPushButton::clicked, this, [this]() { onActionClick("resume"); });
    connect(m_cancelBtn, &QPushButton::clicked, this, [this]() { onActionClick("cancel"); });

    btnRow->addWidget(m_pauseBtn);
    btnRow->addWidget(m_resumeBtn);
    btnRow->addWidget(m_cancelBtn);
    btnRow->addStretch();
    statsPanel->addLayout(btnRow);

    // G-code console
    auto *consoleGroup = new QGroupBox("G-Code Console");
    auto *consoleLay = new QVBoxLayout(consoleGroup);

    m_console = new QTextEdit();
    m_console->setReadOnly(true);
    m_console->setFixedHeight(120);
    m_console->setStyleSheet(
        "QTextEdit { background:#0a0a14; color:#ccc; border:1px solid #2a2a4a; "
        "border-radius:4px; font-family:'Courier New'; font-size:11px; padding:4px; }"
    );
    consoleLay->addWidget(m_console);

    auto *gcodeRow = new QHBoxLayout();
    m_gcodeInput = new QTextEdit();
    m_gcodeInput->setPlaceholderText("Enter G-code...");
    m_gcodeInput->setFixedHeight(36);
    m_gcodeInput->setStyleSheet(
        "QTextEdit { background:#0d0d1a; color:#eee; border:1px solid #2a2a4a; "
        "border-radius:4px; font-family:'Courier New'; font-size:11px; padding:2px 6px; }"
    );
    gcodeRow->addWidget(m_gcodeInput, 1);

    m_sendBtn = new QPushButton("Send");
    m_sendBtn->setFixedSize(60, 34);
    m_sendBtn->setStyleSheet(
        "QPushButton { background:#2980b9; color:white; border:none; border-radius:4px; "
        "font-size:12px; font-weight:bold; } QPushButton:hover { background:#3498db; }"
    );
    connect(m_sendBtn, &QPushButton::clicked, this, &PrinterDetailDialog::sendGCode);
    gcodeRow->addWidget(m_sendBtn);

    consoleLay->addLayout(gcodeRow);
    statsPanel->addWidget(consoleGroup);
    content->addLayout(statsPanel);

    mainLay->addLayout(content);
}

void PrinterDetailDialog::updateStatus(const PrinterStatus &s) {
    m_status = s;

    QColor c;
    if (s.state == "printing") c = QColor(0x00, 0xcc, 0xff);
    else if (s.state == "paused") c = QColor(0xff, 0xcc, 0x00);
    else if (s.state == "error") c = QColor(0xff, 0x33, 0x33);
    else c = QColor(0x88, 0x88, 0x88);

    m_nameLabel->setText(s.name);
    m_nameLabel->setStyleSheet(QString("QLabel { color:%1; }").arg(c.name()));

    m_stateLabel->setText(s.state.toUpper());
    m_stateLabel->setStyleSheet(
        QString("QLabel { background:%1; color:white; border-radius:5px; padding:2px 14px; "
                "font-size:12px; font-weight:bold; }").arg(c.name())
    );

    m_nozzleLabel->setText(QString("%1°C / %2°C").arg(s.nozzleTemp, 0, 'f', 0).arg(s.nozzleTarget, 0, 'f', 0));
    m_bedLabel->setText(QString("%1°C / %2°C").arg(s.bedTemp, 0, 'f', 0).arg(s.bedTarget, 0, 'f', 0));
    m_fileLabel->setText(s.filename.isEmpty() ? "None" : s.filename);
    m_filamentLabel->setText(QString("%1 m").arg(s.filamentUsed / 1000.0, 0, 'f', 2));
    m_durationLabel->setText(QString("%1").arg(s.filename.isEmpty() ? "--" : QString::number(s.totalDuration / 60, 'f', 0) + " min"));

    int pct = qBound(0, (int)(s.progress * 100), 100);
    m_progress->setValue(pct);

    m_pauseBtn->setVisible(s.state == "printing");
    m_resumeBtn->setVisible(s.state == "paused");
    m_cancelBtn->setVisible(s.state == "printing" || s.state == "paused");
}

void PrinterDetailDialog::sendGCode() {
    QString cmd = m_gcodeInput->toPlainText().trimmed();
    if (cmd.isEmpty()) return;

    QString url = QString("http://%1:%2/printer/gcode/script")
                      .arg(m_status.ip).arg(m_status.port);
    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(5000);

    QJsonObject body;
    body["script"] = cmd;
    QNetworkReply *reply = m_nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, cmd]() {
        onGCodeResponse(reply);
        reply->deleteLater();
    });

    appendLog(">>> " + cmd, QColor(0x00, 0xcc, 0xff));
    m_gcodeInput->clear();
}

void PrinterDetailDialog::onGCodeResponse(QNetworkReply *reply) {
    if (reply->error() == QNetworkReply::NoError) {
        appendLog("<<< OK", QColor(0x00, 0xff, 0x66));
    } else {
        appendLog("<<< ERROR: " + reply->errorString(), QColor(0xff, 0x33, 0x33));
    }
}

void PrinterDetailDialog::onActionClick(const QString &action) {
    emit actionTriggered(m_status.name, action);
}

void PrinterDetailDialog::appendLog(const QString &text, const QColor &color) {
    m_console->setTextColor(color);
    m_console->append(QDateTime::currentDateTime().toString("HH:mm:ss ") + text);
}
