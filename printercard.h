#ifndef PRINTERCARD_H
#define PRINTERCARD_H

#include <QFrame>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QNetworkAccessManager>
#include <QHBoxLayout>
#include "webcamwidget.h"

struct PrinterStatus {
    QString name;
    QString state;      // standby, printing, paused, error, complete
    double nozzleTemp = 0;
    double nozzleTarget = 0;
    double bedTemp = 0;
    double bedTarget = 0;
    double progress = 0;
    QString filename;
    double filamentUsed = 0;
    double totalDuration = 0;
    double printDuration = 0;
    bool online = false;
    QString ip;
    int port = 7125;
    QString cameraUrl;
};

class PrinterCard : public QFrame {
    Q_OBJECT
public:
    explicit PrinterCard(const PrinterStatus &initial, QWidget *parent = nullptr);
    void updateStatus(const PrinterStatus &s);
    QString printerName() const { return m_status.name; }
    QString ip() const { return m_status.ip; }
    int port() const { return m_status.port; }
    QString cameraUrl() const { return m_status.cameraUrl; }
    PrinterStatus currentStatus() const { return m_status; }

signals:
    void clicked(const QString &name);
    void actionTriggered(const QString &printerName, const QString &action);
    void sendFileClicked(const QString &printerName);

private:
    void setupUI();
    QColor stateColor(const QString &state) const;
    void mousePressEvent(QMouseEvent *event) override;

    PrinterStatus m_status;
    QLabel *m_nameLabel;
    QLabel *m_statusDot;
    QLabel *m_stateLabel;
    QLabel *m_nozzleLabel;
    QLabel *m_bedLabel;
    QLabel *m_fileLabel;
    QProgressBar *m_progress;
    WebcamWidget *m_webcam;
    QPushButton *m_pauseBtn;
    QPushButton *m_resumeBtn;
    QPushButton *m_cancelBtn;
};

#endif
