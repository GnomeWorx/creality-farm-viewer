#include "webcamwidget.h"
#include <QVBoxLayout>
#include <QUrl>

WebcamWidget::WebcamWidget(const QString &streamUrl, QWidget *parent)
    : QWidget(parent), m_url(streamUrl)
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);

    m_label = new QLabel(this);
    m_label->setMinimumSize(320, 240);
    m_label->setAlignment(Qt::AlignCenter);
    m_label->setStyleSheet("QLabel { background:#0d0d1a; border:1px solid #333; border-radius:4px; color:#555; }");
    m_label->setText("Initialising...");
    lay->addWidget(m_label);

    m_nam = new QNetworkAccessManager(this);
    m_pollTimer = new QTimer(this);
}

void WebcamWidget::setStreamUrl(const QString &url) {
    stop();
    m_url = url;
}

void WebcamWidget::start() {
    if (m_url.isEmpty()) {
        m_label->setText("No Camera");
        return;
    }

    m_isMjpegStream = m_url.contains("action=stream");

    if (m_isMjpegStream) {
        m_label->setText("Connecting...");
        startMJPEGStream();
    } else {
        // Fallback: poll snapshot
        m_pollTimer->setInterval(m_pollInterval);
        connect(m_pollTimer, &QTimer::timeout, this, [this]() { pollSnapshot(); });
        m_pollTimer->start();
    }
}

void WebcamWidget::stop() {
    m_pollTimer->stop();
    disconnect(m_pollTimer, &QTimer::timeout, nullptr, nullptr);
    if (m_streamReply) {
        m_streamReply->disconnect();
        m_streamReply->abort();
        m_streamReply->deleteLater();
        m_streamReply = nullptr;
    }
    m_streamBuffer.clear();
}

void WebcamWidget::startMJPEGStream() {
    if (m_streamReply) {
        m_streamReply->disconnect();
        m_streamReply->abort();
        m_streamReply->deleteLater();
    }
    m_streamBuffer.clear();

    QNetworkRequest req{QUrl(m_url)};
    req.setTransferTimeout(30000);
    m_streamReply = m_nam->get(req);
    connect(m_streamReply, &QNetworkReply::readyRead, this, &WebcamWidget::onStreamReadyRead);
    connect(m_streamReply, &QNetworkReply::finished, this, [this]() {
        if (m_isMjpegStream && m_streamReply) {
            m_streamReply->deleteLater();
            m_streamReply = nullptr;
            startMJPEGStream();
        }
    });
}

void WebcamWidget::onStreamReadyRead() {
    m_streamBuffer.append(m_streamReply->readAll());
    processJpegBuffer();
}

void WebcamWidget::processJpegBuffer() {
    int startIdx = 0;
    const int maxBuffer = 512 * 1024;

    static const QByteArray jpegStart = QByteArray::fromRawData("\xff\xd8", 2);
    static const QByteArray jpegEnd   = QByteArray::fromRawData("\xff\xd9", 2);

    while (true) {
        startIdx = m_streamBuffer.indexOf(jpegStart, startIdx);
        if (startIdx < 0) {
            if (m_streamBuffer.size() > maxBuffer)
                m_streamBuffer.clear();
            return;
        }
        int endIdx = m_streamBuffer.indexOf(jpegEnd, startIdx + 2);
        if (endIdx < 0) {
            if (startIdx > 0) {
                m_streamBuffer.remove(0, startIdx);
                m_streamBuffer.squeeze();
            }
            if (m_streamBuffer.size() > maxBuffer)
                m_streamBuffer.clear();
            return;
        }
        QByteArray frame(m_streamBuffer.constData() + startIdx, endIdx - startIdx + 2);
        m_streamBuffer.remove(0, endIdx + 2);
        m_streamBuffer.squeeze();
        displayFrame(frame);
        startIdx = 0;
    }
}

void WebcamWidget::pollSnapshot() {
    if (m_url.isEmpty()) return;
    static QElapsedTimer throttle;
    if (!throttle.isValid()) throttle.start();
    if (throttle.elapsed() < 30) return;
    throttle.restart();

    QNetworkRequest req{QUrl(m_url)};
    req.setTransferTimeout(2000);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return;
        QByteArray data = reply->readAll();
        if (data.size() > 100)
            displayFrame(data);
    });
}

void WebcamWidget::displayFrame(const QByteArray &jpegData) {
    QPixmap pix;
    if (pix.loadFromData(jpegData)) {
        m_label->setPixmap(pix.scaled(m_label->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}
