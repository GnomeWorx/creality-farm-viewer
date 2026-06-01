#ifndef PRINTERDETAIL_H
#define PRINTERDETAIL_H

#include <QDialog>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTextEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include "printercard.h"
#include "webcamwidget.h"

class PrinterDetailDialog : public QDialog {
    Q_OBJECT
public:
    explicit PrinterDetailDialog(const PrinterStatus &status,
                                  const QString &cameraUrl,
                                  QWidget *parent = nullptr);
    void updateStatus(const PrinterStatus &s);

signals:
    void actionTriggered(const QString &printerName, const QString &action);

private slots:
    void sendGCode();
    void onGCodeResponse(QNetworkReply *reply);
    void onActionClick(const QString &action);

private:
    void setupUI();
    void appendLog(const QString &text, const QColor &color = QColor(0xcc, 0xcc, 0xcc));

    PrinterStatus m_status;
    QString m_cameraUrl;

    QLabel *m_nameLabel;
    QLabel *m_stateLabel;
    QLabel *m_nozzleLabel;
    QLabel *m_bedLabel;
    QLabel *m_fileLabel;
    QLabel *m_filamentLabel;
    QLabel *m_durationLabel;
    QProgressBar *m_progress;
    WebcamWidget *m_webcam;
    QTextEdit *m_console;
    QTextEdit *m_gcodeInput;
    QPushButton *m_sendBtn;
    QPushButton *m_pauseBtn;
    QPushButton *m_resumeBtn;
    QPushButton *m_cancelBtn;
    QNetworkAccessManager *m_nam;
};

#endif
