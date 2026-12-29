#include "Plugin.h"

#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QUrl>

extern void qml_register_types_io_github_icebear67_plasmamenubarstats();

namespace {

class ThemeIconImageProvider : public QQuickImageProvider
{
public:
    ThemeIconImageProvider()
        : QQuickImageProvider(QQuickImageProvider::Pixmap)
    {
    }

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override
    {
        const int targetW = (requestedSize.width() > 0) ? requestedSize.width() : 16;
        const int targetH = (requestedSize.height() > 0) ? requestedSize.height() : 16;
        const QSize targetSize(targetW, targetH);
        const QString iconName = QUrl::fromPercentEncoding(id.toUtf8());

        QIcon icon = QIcon::fromTheme(iconName);
        if (icon.isNull()) {
            icon = QIcon::fromTheme(QStringLiteral("application-x-executable"));
        }

        QPixmap pixmap;
        if (!icon.isNull()) {
            pixmap = icon.pixmap(targetSize);
        }

        if (pixmap.isNull()) {
            // Minimal neutral placeholder only when no icon theme exists (e.g. headless test runner)
            pixmap = QPixmap(targetSize);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(128, 128, 128, 140));
            const qreal inset = 2.0;
            painter.drawRoundedRect(
                QRectF(inset, inset, targetW - 2.0 * inset, targetH - 2.0 * inset),
                3.0,
                3.0);
        }

        if (size) {
            *size = pixmap.size();
        }
        return pixmap;
    }
};

} // namespace

PlasmaMenubarStatsPlugin::PlasmaMenubarStatsPlugin(QObject *parent)
    : QQmlEngineExtensionPlugin(parent)
{
    volatile auto registration = &qml_register_types_io_github_icebear67_plasmamenubarstats;
    Q_UNUSED(registration);
}

void PlasmaMenubarStatsPlugin::initializeEngine(QQmlEngine *engine, const char *uri)
{
    Q_UNUSED(uri);
    if (engine && !engine->imageProvider(QStringLiteral("themeicon"))) {
        engine->addImageProvider(QStringLiteral("themeicon"), new ThemeIconImageProvider());
    }
}
