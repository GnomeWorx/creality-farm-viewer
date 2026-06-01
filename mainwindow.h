#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QStatusBar>
#include <QDir>
#include "printercard.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() = default;

private slots:
    void pollStatus();
    void onStatusReply(QNetworkReply *reply, const QString &printerName);
    void onCardClicked(const QString &name);
    void onActionTriggered(const QString &printerName, const QString &action);
    void onSendFileClicked(const QString &printerName);

private:
    void addPrinterCard(const PrinterStatus &initial);
    void setupStyleSheet();
    void updateFarmSummary();

    QWidget *m_central;
    QWidget *m_cardsContainer;
    QHBoxLayout *m_cardsLayout;
    QLabel *m_summaryLabel;
    QTimer *m_timer;
    QNetworkAccessManager *m_nam;
    QMap<QString, PrinterCard*> m_cards;
    QMap<QString, PrinterStatus> m_statuses;
};

#endif
