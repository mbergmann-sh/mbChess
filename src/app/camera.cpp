// SPDX-License-Identifier: GPL-3.0-or-later
#include "camera.h"

#include <QBuffer>
#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QTransform>
#include <QVBoxLayout>

#ifdef MBCHESS_HAVE_CAMERA
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QCamera>
#include <QCameraDevice>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QVideoFrame>
#include <QVideoSink>
#else
#include <QAbstractVideoSurface>
#include <QCamera>
#include <QCameraInfo>
#include <QVideoFrame>
#include <QVideoSurfaceFormat>
#endif
#endif

namespace {
const char *const kFakeId = "mbchess-test-picture";
constexpr int kFrameMs = 100; // ~10 pictures per second

bool fakeCamera() { return !qEnvironmentVariableIsEmpty("MBCHESS_FAKE_CAMERA"); }
} // namespace

#if defined(MBCHESS_HAVE_CAMERA) && QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
// Qt 5: the camera hands its pictures to a video surface
class CameraSurface : public QAbstractVideoSurface
{
public:
    explicit CameraSurface(CameraSource *source) : QAbstractVideoSurface(source), m_source(source) {}

    QList<QVideoFrame::PixelFormat> supportedPixelFormats(QAbstractVideoBuffer::HandleType type) const override
    {
        if (type != QAbstractVideoBuffer::NoHandle)
            return {};
        return { QVideoFrame::Format_RGB32,  QVideoFrame::Format_ARGB32, QVideoFrame::Format_RGB24,
                 QVideoFrame::Format_BGR32,  QVideoFrame::Format_YUYV,   QVideoFrame::Format_UYVY,
                 QVideoFrame::Format_NV12,   QVideoFrame::Format_YUV420P, QVideoFrame::Format_Jpeg };
    }

    bool present(const QVideoFrame &frame) override
    {
        if (m_source->m_last.isValid() && m_source->m_last.elapsed() < kFrameMs)
            return true; // only every ~100 ms: converting costs time
        const QImage image = frame.image(); // Qt 5.15
        if (!image.isNull())
            m_source->deliver(image);
        return true;
    }

private:
    CameraSource *m_source;
};
#endif

struct CameraSource::Private
{
#ifdef MBCHESS_HAVE_CAMERA
    QCamera *camera = nullptr;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QMediaCaptureSession session;
    QVideoSink *sink = nullptr;
#else
    CameraSurface *surface = nullptr;
#endif
#endif
};

CameraSource::CameraSource(QObject *parent)
    : QObject(parent)
    , d(new Private)
{
}

CameraSource::~CameraSource()
{
    stop();
    delete d;
}

bool CameraSource::available()
{
#ifdef MBCHESS_HAVE_CAMERA
    return true;
#else
    return fakeCamera();
#endif
}

QVector<CameraSource::Device> CameraSource::devices()
{
    QVector<Device> list;
#ifdef MBCHESS_HAVE_CAMERA
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    for (const QCameraDevice &c : QMediaDevices::videoInputs())
        list.append({ QString::fromLatin1(c.id()), c.description() });
#else
    for (const QCameraInfo &c : QCameraInfo::availableCameras())
        list.append({ c.deviceName(), c.description() });
#endif
#endif
    if (fakeCamera())
        list.append({ QLatin1String(kFakeId), tr("Test picture") });
    return list;
}

bool CameraSource::start(const QString &deviceId, QString *error)
{
    stop();
    m_last.invalidate();
    if (deviceId == QLatin1String(kFakeId)) {
        // a moving test picture instead of a webcam
        m_fakeTimer = new QTimer(this);
        m_fakeTimer->setInterval(kFrameMs);
        connect(m_fakeTimer, &QTimer::timeout, this, [this] {
            QImage img(320, 240, QImage::Format_RGB32);
            const int shift = (m_fakeCount++ * 4) % 320;
            QPainter p(&img);
            QLinearGradient g(shift, 0, shift + 320, 240);
            g.setColorAt(0, QColor(30, 90, 160));
            g.setColorAt(0.5, QColor(220, 170, 60));
            g.setColorAt(1, QColor(30, 90, 160));
            g.setSpread(QGradient::RepeatSpread);
            p.fillRect(img.rect(), g);
            p.setPen(Qt::white);
            QFont f = p.font();
            f.setPixelSize(28);
            f.setBold(true);
            p.setFont(f);
            p.drawText(img.rect(), Qt::AlignCenter,
                       QStringLiteral("mbChess\n%1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))));
            p.end();
            deliver(img);
        });
        m_fakeTimer->start();
        m_running = true;
        return true;
    }
#ifdef MBCHESS_HAVE_CAMERA
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QCameraDevice device = QMediaDevices::defaultVideoInput();
    for (const QCameraDevice &c : QMediaDevices::videoInputs())
        if (QString::fromLatin1(c.id()) == deviceId)
            device = c;
    if (device.isNull()) {
        if (error)
            *error = tr("No camera found.");
        return false;
    }
    d->camera = new QCamera(device, this);
    d->sink = new QVideoSink(this);
    d->session.setCamera(d->camera);
    d->session.setVideoSink(d->sink);
    connect(d->sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &f) {
        if (m_last.isValid() && m_last.elapsed() < kFrameMs)
            return; // only every ~100 ms: converting costs time
        const QImage image = f.toImage();
        if (!image.isNull())
            deliver(image);
    });
    connect(d->camera, &QCamera::errorOccurred, this, [this](QCamera::Error, const QString &text) {
        emit errorOccurred(tr("Camera: %1").arg(text));
    });
    d->camera->start();
#else
    QCameraInfo info = QCameraInfo::defaultCamera();
    for (const QCameraInfo &c : QCameraInfo::availableCameras())
        if (c.deviceName() == deviceId)
            info = c;
    if (info.isNull()) {
        if (error)
            *error = tr("No camera found.");
        return false;
    }
    d->camera = new QCamera(info, this);
    d->surface = new CameraSurface(this);
    d->camera->setViewfinder(d->surface);
    connect(d->camera, &QCamera::errorOccurred, this, [this] {
        emit errorOccurred(tr("Camera: %1").arg(d->camera ? d->camera->errorString() : QString()));
    });
    d->camera->start();
#endif
    m_running = true;
    return true;
#else
    if (error)
        *error = tr("This mbChess was built without Qt Multimedia: no camera.");
    return false;
#endif
}

void CameraSource::stop()
{
    if (m_fakeTimer) {
        m_fakeTimer->stop();
        m_fakeTimer->deleteLater();
        m_fakeTimer = nullptr;
    }
#ifdef MBCHESS_HAVE_CAMERA
    if (d->camera) {
        d->camera->stop();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        d->session.setCamera(nullptr);
        d->session.setVideoSink(nullptr);
        d->sink->deleteLater();
        d->sink = nullptr;
#else
        d->camera->setViewfinder(static_cast<QAbstractVideoSurface *>(nullptr));
        d->surface->deleteLater();
        d->surface = nullptr;
#endif
        d->camera->deleteLater();
        d->camera = nullptr;
    }
#endif
    m_running = false;
}

void CameraSource::deliver(const QImage &image)
{
    m_last.start();
    emit frame(image);
}

QByteArray encodeCameraFrame(const QImage &image)
{
    QImage small = image;
    if (small.width() > 320 || small.height() > 240)
        small = small.scaled(320, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    small.convertToFormat(QImage::Format_RGB32).save(&buffer, "JPG", 60);
    return data;
}

// ---------------------------------------------------------------------------

CameraPanel::CameraPanel(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    m_peer = new QLabel(this);
    m_peer->setAlignment(Qt::AlignCenter);
    m_peer->setMinimumSize(240, 180);
    m_peer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_peer->setWordWrap(true);
    m_peer->setStyleSheet(QStringLiteral("QLabel { background: #1e1e1e; color: #cccccc; }"));
    m_own = new QLabel(this);
    m_own->setAlignment(Qt::AlignCenter);
    m_own->setFixedSize(160, 120);
    m_own->setStyleSheet(QStringLiteral("QLabel { background: #1e1e1e; color: #888888; }"));
    m_device = new QComboBox(this);
    m_toggle = new QPushButton(this);
    m_toggle->setCheckable(true);
    m_note = new QLabel(this);
    m_note->setWordWrap(true);
    auto *side = new QVBoxLayout;
    side->addWidget(m_device);
    side->addWidget(m_toggle);
    side->addWidget(m_note, 1);
    auto *bottom = new QHBoxLayout;
    bottom->addWidget(m_own);
    bottom->addLayout(side, 1);
    layout->addWidget(m_peer, 1);
    layout->addLayout(bottom);
    connect(m_toggle, &QPushButton::toggled, this, &CameraPanel::cameraToggled);
    fillDevices();
    retranslate();
    setAvailable(false, QString());
}

void CameraPanel::fillDevices()
{
    const QString current = selectedDevice();
    m_device->clear();
    for (const CameraSource::Device &dev : CameraSource::devices()) {
        m_device->addItem(dev.name, dev.id);
        if (dev.id == current)
            m_device->setCurrentIndex(m_device->count() - 1);
    }
}

QString CameraPanel::selectedDevice() const { return m_device->currentData().toString(); }

void CameraPanel::retranslate()
{
    fillDevices(); // the name of the test picture is translated
    m_toggle->setText(m_cameraOn ? tr("Switch the camera &off") : tr("Switch the camera &on"));
    m_note->setText(CameraSource::available()
                        ? tr("Your opponent sees your picture only while your camera is on. There is no sound.")
                        : tr("This mbChess was built without Qt Multimedia: no camera."));
    if (m_device->count() == 0 && CameraSource::available())
        m_note->setText(tr("No camera found."));
    if (!m_cameraOn)
        m_own->setText(tr("Your camera\nis off"));
    updatePeerText();
}

void CameraPanel::updatePeerText()
{
    if (m_peerOn && m_available && !m_lastPeer.isNull())
        return; // the picture is shown
    m_peer->setPixmap(QPixmap());
    if (!m_available)
        m_peer->setText(tr("Camera pictures work in games against another mbChess (menu Online > Offer a game / Join a game)."));
    else if (!m_peerOn)
        m_peer->setText(tr("The camera of %1 is off.").arg(m_peerName));
    else
        m_peer->setText(tr("Waiting for the picture of %1 ...").arg(m_peerName));
}

void CameraPanel::setAvailable(bool available, const QString &peerName)
{
    m_available = available;
    m_peerName = peerName;
    m_toggle->setEnabled(available && m_device->count() > 0);
    m_device->setEnabled(m_device->count() > 0 && !m_cameraOn);
    if (!available) {
        m_peerOn = false;
        m_lastPeer = QImage();
    }
    updatePeerText();
}

void CameraPanel::showPeerFrame(const QImage &image)
{
    if (!m_available || !m_peerOn)
        return;
    m_lastPeer = image;
    m_peer->setPixmap(QPixmap::fromImage(image.scaled(m_peer->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}

void CameraPanel::setPeerCameraOn(bool on)
{
    m_peerOn = on;
    if (!on)
        m_lastPeer = QImage();
    updatePeerText();
}

void CameraPanel::showOwnFrame(const QImage &image)
{
    if (!m_cameraOn)
        return;
    // like a mirror: the own picture mirrored, as people expect it
    const QImage mirrored = image.transformed(QTransform().scale(-1, 1));
    m_own->setPixmap(QPixmap::fromImage(mirrored.scaled(m_own->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}

void CameraPanel::setCameraOn(bool on)
{
    m_cameraOn = on;
    {
        const QSignalBlocker block(m_toggle);
        m_toggle->setChecked(on);
    }
    m_device->setEnabled(m_device->count() > 0 && !on);
    if (!on)
        m_own->setPixmap(QPixmap());
    retranslate();
}
