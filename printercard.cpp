#include "printercard.h"
#include <QMouseEvent>
#include <QFont>

PrinterCard::PrinterCard(const PrinterStatus &initial, QWidget *parent)
    : QFrame(parent), m_status(initial)
{
    setupUI();
    updateStatus(initial);
}

void PrinterCard::setupUI() {
    setObjectName("printerCard");
    setFixedWidth(420);
    setMinimumHeight(360);
    setCursor(Qt::PointingHandCursor);

    auto *mainLay = new QVBoxLayout(this);
    mainLay->setSpacing(12);
    mainLay->setContentsMargins(16, 16, 16, 16);

    // ── Card Header ──
    auto *header = new QHBoxLayout();
    header->setSpacing(10);

    m_statusDot = new QLabel();
    m_statusDot->setFixedSize(10, 10);
    header->addWidget(m_statusDot);

    m_nameLabel = new QLabel(m_status.name);
    m_nameLabel->setObjectName("printerName");
    QFont nf = m_nameLabel->font();
    nf.setPointSize(16);
    nf.setBold(true);
    m_nameLabel->setFont(nf);
    header->addWidget(m_nameLabel);

    m_stateLabel = new QLabel();
    m_stateLabel->setObjectName("stateBadge");
    QFont sf = m_stateLabel->font();
    sf.setPointSize(10);
    sf.setBold(true);
    m_stateLabel->setFont(sf);
    m_stateLabel->setFixedHeight(24);
    header->addWidget(m_stateLabel);

    m_fileLabel = new QLabel();
    m_fileLabel->setObjectName("fileLabel");
    QFont ff = m_fileLabel->font();
    ff.setPointSize(10);
    m_fileLabel->setFont(ff);
    m_fileLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_fileLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    header->addWidget(m_fileLabel);

    mainLay->addLayout(header);

    // ── Camera (16:9 ratio, hero) ──
    m_webcam = new WebcamWidget(m_status.cameraUrl, this);
    m_webcam->setMinimumHeight(190);
    m_webcam->setStyleSheet("WebcamWidget { border-radius:4px; background:#000; }");
    mainLay->addWidget(m_webcam, 1);

    // ── Status Info Bar ──
    auto *infoBar = new QHBoxLayout();
    infoBar->setSpacing(20);

    m_nozzleLabel = new QLabel();
    m_nozzleLabel->setObjectName("tempLabel");
    QFont tf = m_nozzleLabel->font();
    tf.setPointSize(12);
    tf.setBold(true);
    m_nozzleLabel->setFont(tf);
    infoBar->addWidget(m_nozzleLabel);

    m_bedLabel = new QLabel();
    m_bedLabel->setObjectName("tempLabel");
    m_bedLabel->setFont(tf);
    infoBar->addWidget(m_bedLabel);

    m_progress = new QProgressBar();
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(8);
    m_progress->setObjectName("printProgress");
    m_progress->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    infoBar->addWidget(m_progress, 1);

    mainLay->addLayout(infoBar);

    // ── Action Buttons ──
    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);

    auto makeBtn = [](const QString &text, const QString &objName, const QColor &bg, const QColor &hover) {
        auto *btn = new QPushButton(text);
        btn->setObjectName(objName);
        btn->setFixedHeight(30);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            QString("QPushButton { background:%1; color:white; border:none; border-radius:4px; "
                    "font-size:11px; font-weight:600; padding:0 18px; } "
                    "QPushButton:hover { background:%2; }")
                .arg(bg.name()).arg(hover.name())
        );
        return btn;
    };

    m_pauseBtn = makeBtn("Pause", "actionPause",
        QColor(0xd4, 0x8a, 0x10), QColor(0xe8, 0x9e, 0x24));
    m_resumeBtn = makeBtn("Resume", "actionResume",
        QColor(0x2a, 0x8c, 0x5a), QColor(0x34, 0xa8, 0x6e));
    m_cancelBtn = makeBtn("Cancel", "actionCancel",
        QColor(0xb8, 0x34, 0x28), QColor(0xcc, 0x42, 0x34));
    auto *browseBtn = new QPushButton("Models");
    browseBtn->setObjectName("actionBrowse");
    browseBtn->setFixedHeight(30);
    browseBtn->setCursor(Qt::PointingHandCursor);
    browseBtn->setStyleSheet(
        "QPushButton { background:#2a3a5a; color:white; border:none; border-radius:4px; "
        "font-size:10px; font-weight:600; padding:0 12px; }"
        "QPushButton:hover { background:#3a4a7a; }"
    );
    connect(browseBtn, &QPushButton::clicked, this, [this]() {
        emit sendFileClicked(m_status.name);
    });

    connect(m_pauseBtn, &QPushButton::clicked, this, [this]() { emit actionTriggered(m_status.name, "pause"); });
    connect(m_resumeBtn, &QPushButton::clicked, this, [this]() { emit actionTriggered(m_status.name, "resume"); });
    connect(m_cancelBtn, &QPushButton::clicked, this, [this]() { emit actionTriggered(m_status.name, "cancel"); });

    btnRow->addWidget(m_pauseBtn);
    btnRow->addWidget(m_resumeBtn);
    btnRow->addWidget(m_cancelBtn);
    btnRow->addStretch();
    btnRow->addWidget(browseBtn);
    mainLay->addLayout(btnRow);

    setLayout(mainLay);
}

void PrinterCard::updateStatus(const PrinterStatus &s) {
    m_status = s;

    // Status indicator
    QColor dotColor = stateColor(s.state);
    m_statusDot->setStyleSheet(
        QString("QLabel { background:%1; border-radius:5px; min-width:10px; min-height:10px; }").arg(dotColor.name())
    );

    // Status badge
    QString stateText = s.state.isEmpty() ? "OFFLINE" : s.state.toUpper();
    QColor tagBg = stateColor(s.state);
    QColor tagText = (s.state == "paused") ? QColor(0x21, 0x25, 0x29) : QColor(0xff, 0xff, 0xff);
    m_stateLabel->setText(stateText);
    m_stateLabel->setStyleSheet(
        QString("#stateBadge { background:%1; color:%2; border-radius:4px; padding:1px 12px; "
                "font-size:10px; font-weight:bold; }")
            .arg(tagBg.name()).arg(tagText.name())
    );

    // Temperatures
    bool nActive = s.nozzleTarget > 0;
    bool bActive = s.bedTarget > 0;

    QString nStr = nActive
        ? QString("%1° / %2°").arg(s.nozzleTemp, 0, 'f', 0).arg(s.nozzleTarget, 0, 'f', 0)
        : QString("%1°").arg(s.nozzleTemp, 0, 'f', 0);
    m_nozzleLabel->setText(QString("Noz: %1").arg(nStr));
    m_nozzleLabel->setStyleSheet(QString("#tempLabel { color:%1; font-size:12px; font-weight:bold; }")
        .arg(nActive ? "#e8a040" : "#7a8"));

    QString bStr = bActive
        ? QString("%1° / %2°").arg(s.bedTemp, 0, 'f', 0).arg(s.bedTarget, 0, 'f', 0)
        : QString("%1°").arg(s.bedTemp, 0, 'f', 0);
    m_bedLabel->setText(QString("Bed: %1").arg(bStr));
    m_bedLabel->setStyleSheet(QString("#tempLabel { color:%1; font-size:12px; font-weight:bold; }")
        .arg(bActive ? "#c06838" : "#7a8"));

    // Progress bar
    int pct = qBound(0, (int)(s.progress * 100), 100);
    m_progress->setValue(pct);

    if (s.state == "printing" || s.state == "paused") {
        m_progress->setFixedHeight(8);
        m_progress->setStyleSheet(
            "#printProgress { background:#1a1a2e; border:none; border-radius:4px; }"
            "#printProgress::chunk { background:#3a9b6a; border-radius:4px; }"
        );
    } else if (s.state == "complete") {
        m_progress->setFixedHeight(8);
        m_progress->setStyleSheet(
            "#printProgress { background:#1a1a2e; border:none; border-radius:4px; }"
            "#printProgress::chunk { background:#3a9b6a; border-radius:4px; }"
        );
    } else {
        m_progress->setFixedHeight(0);
    }

    // Filename (right side of header)
    if (s.state == "printing" || s.state == "paused" || s.state == "complete") {
        m_fileLabel->setText(s.filename);
        m_fileLabel->setStyleSheet("#fileLabel { color:#8a9; font-size:10px; }");
    } else {
        m_fileLabel->setText(s.online ? "Ready" : "Offline");
        m_fileLabel->setStyleSheet("#fileLabel { color:#556; font-size:10px; }");
    }

    // Buttons
    m_pauseBtn->setVisible(s.state == "printing");
    m_resumeBtn->setVisible(s.state == "paused");
    m_cancelBtn->setVisible(s.state == "printing" || s.state == "paused");
}

QColor PrinterCard::stateColor(const QString &state) const {
    if (state == "printing") return QColor(0x3a, 0x9b, 0xea);  // blue #3A9BEA
    if (state == "paused")   return QColor(0xd4, 0x8a, 0x10);  // amber #D48A10
    if (state == "error")    return QColor(0xb8, 0x34, 0x28);  // red #B83428
    if (state == "complete") return QColor(0x3a, 0x9b, 0x6a);  // green #3A9B6A
    if (state == "standby" || state == "ready") return QColor(0x6a, 0x7a, 0x8a);  // grey #6A7A8A
    return QColor(0x4a, 0x5a, 0x6a);
}

void PrinterCard::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton)
        emit clicked(m_status.name);
    QFrame::mousePressEvent(event);
}
