#ifndef WEBCAMWIDGET_H
#define WEBCAMWIDGET_H

#include <QWidget>
#include <QLabel>
#include <QTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPixmap>
#include <QByteArray>
#include <QElapsedTimer>

class WebcamWidget : public QWidget {
    Q_OBJECT
public:
    explicit WebcamWidget(const QString &streamUrl, QWidget *parent = nullptr);
    void setStreamUrl(const QString &url);
    void start();
    void stop();

private slots:
    void onStreamReadyRead();

private:
    void startMJPEGStream();
    void processJpegBuffer();
    void pollSnapshot();
    void displayFrame(const QByteArray &jpegData);

    QLabel *m_label;
    QTimer *m_pollTimer;
    QNetworkAccessManager *m_nam;
    QString m_url;
    QNetworkReply *m_streamReply = nullptr;
    QByteArray m_streamBuffer;

    bool m_isMjpegStream = false;  // true for MJPG-Streamer, false for snapshot polling
    int m_pollInterval = 100;      // ms between snapshot polls (for polling mode)
};

#endif
