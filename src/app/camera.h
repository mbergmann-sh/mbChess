// SPDX-License-Identifier: GPL-3.0-or-later
// mbChess - the window "Camera" of games against another mbChess (menu Online, own server):
// the opponent's camera picture large, the own one small. CameraSource takes pictures from
// a webcam (Qt Multimedia; Qt 5 and Qt 6 differ here), about 10 per second; OnlineController
// sends them as small JPEGs over the game's connection (LanSession). The camera is off until
// the user switches it on, every time.
// MBCHESS_FAKE_CAMERA=1 adds a test picture as camera (for tests without a webcam).
#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QTimer;

class CameraSource : public QObject
{
    Q_OBJECT
public:
    struct Device
    {
        QString id, name;
    };

    explicit CameraSource(QObject *parent = nullptr);
    ~CameraSource() override;

    static bool available();             // built with Qt Multimedia
    static QVector<Device> devices();
    bool start(const QString &deviceId, QString *error = nullptr);
    void stop();
    bool isRunning() const { return m_running; }

signals:
    void frame(const QImage &image);     // at most ~10 per second
    void errorOccurred(const QString &text);

private:
    friend class CameraSurface;
    void deliver(const QImage &image);   // throttles

    bool m_running = false;
    QElapsedTimer m_last;
    QTimer *m_fakeTimer = nullptr;
    int m_fakeCount = 0;
    struct Private;
    Private *d = nullptr;
};

// JPEG of a camera picture for sending: at most 320 x 240, quality 60
QByteArray encodeCameraFrame(const QImage &image);

class CameraPanel : public QWidget
{
    Q_OBJECT
public:
    explicit CameraPanel(QWidget *parent = nullptr);
    void retranslate();

    // What the panel can do now: only in a game with another mbChess that can show pictures
    void setAvailable(bool available, const QString &peerName);
    void showPeerFrame(const QImage &image);
    void setPeerCameraOn(bool on);
    void showOwnFrame(const QImage &image);
    void setCameraOn(bool on);           // button text, preview
    QString selectedDevice() const;
    void fillDevices();

signals:
    void cameraToggled(bool on);

private:
    void updatePeerText();

    QLabel *m_peer;
    QLabel *m_own;
    QComboBox *m_device;
    QPushButton *m_toggle;
    QLabel *m_note;
    bool m_available = false, m_peerOn = false, m_cameraOn = false;
    QString m_peerName;
    QImage m_lastPeer;
};
