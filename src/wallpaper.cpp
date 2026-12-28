#include "wallpaper.h"

#include "layershell.h"
#include "settings.h"
#include "theme.h"
#include "wallpaperprovider.h"

#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QSaveFile>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrentRun>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
QString statePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/hypocrisy/wallpaper"_L1;
}

QString writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit())
        return {};
    return u"Cannot save %1: %2"_s.arg(path, file.errorString());
}

void drawBackdrop(QPainter &painter, const QRect &monitor, const QImage &logo, qreal scale)
{
    const qreal w = monitor.width();
    const qreal h = monitor.height();
    const auto band = [&](const QRectF &rect, const QColor &color) {
        painter.save();
        painter.translate(rect.center());
        painter.rotate(35);
        painter.translate(-rect.center());
        painter.fillRect(rect, color);
        painter.restore();
    };
    painter.save();
    painter.setClipRect(monitor);
    painter.translate(monitor.topLeft());
    band(QRectF(w * 0.68, -h * 0.3, w * 0.8, h * 1.6), QColor(0x55, 0x46, 0x70));
    band(QRectF(w * 0.84, -h * 0.2, w * 0.4, h * 1.3), QColor(0x86, 0x6e, 0xb0));
    painter.setOpacity(0.25);
    const qreal margin = 48 * scale;
    const qreal size = 180 * scale;
    painter.drawImage(QRectF(margin, h - margin - size, size, size), logo);
    painter.restore();
}

// Fills the monitor and crops what does not fit.
void drawImage(QPainter &painter, const QRect &monitor, const QImage &image)
{
    const QSizeF size = QSizeF(monitor.size()).scaled(image.size(), Qt::KeepAspectRatio);
    const QRectF source(QPointF((image.width() - size.width()) / 2, (image.height() - size.height()) / 2), size);
    // Scale in one good pass: the painter alone aliases large images.
    const QImage scaled = image.copy(source.toRect())
                              .scaled(monitor.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    painter.drawImage(monitor.topLeft(), scaled);
}

// Returns an error message, empty on success.
QString read(const QString &path, QImage &picture)
{
    if (path.isEmpty())
        return {};
    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (reader.read(&picture))
        return {};
    return u"Cannot read %1: %2"_s.arg(path, reader.errorString());
}

// The layout is in device pixels; scale is how many of them make one of ours.
QImage paint(const QImage &picture, const RootPixmap::Layout &layout, qreal scale)
{
    QImage canvas(layout.size, QImage::Format_RGB32);
    canvas.fill(QColor(0x1a, 0x1b, 0x26));
    QPainter painter(&canvas);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const QImage logo(u":/hypocrisy/assets/logo.png"_s);
    for (const QRect &monitor : layout.monitors) {
        if (picture.isNull())
            drawBackdrop(painter, monitor, logo, scale);
        else
            drawImage(painter, monitor, picture);
    }
    return canvas;
}

QString render(const QString &path, const RootPixmap::Layout &layout, qreal scale)
{
    QImage picture;
    // On Wayland this only finds out whether it can be shown.
    if (!LayerShell::active() && layout.size.isEmpty())
        return u"Cannot read the screen layout"_s;
    if (const QString error = read(path, picture); !error.isEmpty() || LayerShell::active())
        return error;
    return RootPixmap::set(paint(picture, layout, scale));
}
}

QImage WallpaperProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const qsizetype slash = id.indexOf(u'/');
    const int width = id.left(slash).toInt();
    const QString path = QUrl::fromPercentEncoding(id.mid(slash + 1).toUtf8());
    QImage picture;
    if (slash < 0 || width <= 0 || requestedSize.isEmpty() || !read(path, picture).isEmpty())
        return {};
    *size = requestedSize;
    const qreal scale = qreal(requestedSize.width()) / width;
    return paint(picture, {requestedSize, {QRect(QPoint(), requestedSize)}}, scale);
}

Wallpaper::Wallpaper(QObject *parent) : QObject(parent)
{
    connect(Settings::instance(), &Settings::changed, this, &Wallpaper::directoryChanged);
    m_matugen.setStandardInputFile(QProcess::nullDevice());
    m_matugen.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_matugen, &QProcess::stateChanged, this, &Wallpaper::busyChanged);
    connect(&m_matugen, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        finishPalette(code == 0 && status == QProcess::NormalExit);
    });
    connect(&m_matugen, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finishPalette(false);
    });

    // Plugging a monitor changes several things in a row; redraw once.
    m_layoutTimer.setSingleShot(true);
    m_layoutTimer.setInterval(250ms);
    connect(&m_layoutTimer, &QTimer::timeout, this, [this] {
        if (!m_drawing && RootPixmap::layout() != m_layout)
            draw(m_currentPath);
    });
    const auto follow = [this](QScreen *screen) {
        connect(screen, &QScreen::geometryChanged, &m_layoutTimer, qOverload<>(&QTimer::start));
    };
    for (QScreen *screen : QGuiApplication::screens())
        follow(screen);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this, follow](QScreen *screen) {
        follow(screen);
        m_layoutTimer.start();
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, &m_layoutTimer, qOverload<>(&QTimer::start));

    restore();
}

Wallpaper::~Wallpaper()
{
    m_matugen.disconnect(this);
}

QString Wallpaper::directory() const
{
    const QString folder = Settings::instance()->folder(u"folders/wallpapers"_s);
    return folder.isEmpty() ? QDir::homePath() + "/Wallpaper"_L1 : folder;
}

QStringList Wallpaper::nameFilters() const
{
    QStringList filters;
    const QList<QByteArray> supported = QImageReader::supportedImageFormats();
    for (const char *format : {"png", "jpg", "jpeg", "webp", "bmp"}) {
        if (supported.contains(format))
            filters << "*."_L1 + QLatin1StringView(format);
    }
    return filters;
}

void Wallpaper::setMessage(const QString &message)
{
    if (message == m_message)
        return;
    m_message = message;
    emit messageChanged();
}

void Wallpaper::apply(const QString &path)
{
    setMessage({});
    draw(path);
}

void Wallpaper::restore()
{
    setMessage({});
    QString path;
    QFile state(statePath());
    if (state.open(QIODevice::ReadOnly))
        path = QString::fromUtf8(state.readAll()).trimmed();
    if (!path.isEmpty() && !QFileInfo(path).isFile()) {
        setMessage(u"Saved wallpaper is unavailable: "_s + path);
        path.clear();
    }
    draw(path);
}

void Wallpaper::draw(const QString &path)
{
    if (m_drawing) {
        m_pending = true;
        m_pendingPath = path;
        return;
    }
    m_drawing = true;
    emit busyChanged();
    m_layout = RootPixmap::layout();

    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, path] {
        watcher->deleteLater();
        drawn(path, watcher->result());
    });
    watcher->setFuture(QtConcurrent::run(render, path, m_layout, qGuiApp->devicePixelRatio()));
}

void Wallpaper::drawn(const QString &path, const QString &error)
{
    m_drawing = false;
    emit busyChanged();
    if (m_pending) {
        m_pending = false;
        draw(m_pendingPath);
        return;
    }
    if (!error.isEmpty()) {
        qWarning("%s", qPrintable(error));
        setMessage(error);
        setReady();
        return;
    }
    if (path != m_currentPath) {
        m_currentPath = path;
        emit currentPathChanged();
        // Keep the saved path if it is only missing for now.
        if (m_message.isEmpty())
            setMessage(writeFile(statePath(), path.toUtf8() + '\n'));
    } else if (path.isEmpty() && m_message.isEmpty() && QFileInfo::exists(statePath())) {
        setMessage(writeFile(statePath(), "\n"));
    }
    setReady();
    // A monitor changed while this was being drawn.
    if (RootPixmap::layout() != m_layout)
        m_layoutTimer.start();
    generatePalette();
}

void Wallpaper::setReady()
{
    if (m_ready)
        return;
    m_ready = true;
    emit readyChanged();
}

void Wallpaper::generatePalette()
{
    // A running Matugen starts over for the new wallpaper when it finishes.
    if (m_currentPath.isEmpty() || m_matugen.state() != QProcess::NotRunning)
        return;
    QFile existing(Theme::palettePath());
    if (existing.open(QIODevice::ReadOnly)
        && QJsonDocument::fromJson(existing.readAll()).object()["source"_L1].toString() == m_currentPath)
        return;

    m_paletteSource = m_currentPath;
    m_matugenDir = std::make_unique<QTemporaryDir>();
    for (const char *name : {"matugen.toml", "d77-palette.json"})
        QFile::copy(":/hypocrisy/assets/"_L1 + QLatin1StringView(name), m_matugenDir->filePath(QLatin1StringView(name)));
    m_matugen.setWorkingDirectory(m_matugenDir->path());
    m_matugen.start(u"matugen"_s, {u"-c"_s, u"matugen.toml"_s, u"image"_s, m_paletteSource,
                                   u"--source-color-index"_s, u"0"_s, u"-t"_s, u"scheme-vibrant"_s,
                                   u"-m"_s, u"dark"_s, u"-q"_s});
}

void Wallpaper::finishPalette(bool ok)
{
    if (m_paletteSource != m_currentPath) {
        // Not from inside the process's own signal.
        QMetaObject::invokeMethod(this, &Wallpaper::generatePalette, Qt::QueuedConnection);
        return;
    }
    QJsonObject palette;
    QFile file(m_matugenDir->filePath(u"palette.json"_s));
    if (ok && file.open(QIODevice::ReadOnly))
        palette = QJsonDocument::fromJson(file.readAll()).object();
    if (palette.isEmpty()) {
        const QString output = QString::fromUtf8(m_matugen.readAll()).trimmed();
        if (!output.isEmpty())
            qWarning("matugen: %s", qPrintable(output));
        setMessage(u"Wallpaper applied, but Matugen could not make its palette."_s);
    } else {
        palette["source"_L1] = m_paletteSource;
        setMessage(writeFile(Theme::palettePath(), QJsonDocument(palette).toJson()));
    }
    m_matugenDir.reset();
}
