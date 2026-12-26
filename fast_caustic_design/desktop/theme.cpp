#include "theme.h"
#include <QApplication>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPolygonF>
#include <QStyleFactory>
#include <QWidget>

namespace {
struct IconPaths {
    QString up;
    QString down;
    QString upDisabled;
    QString downDisabled;
    QString check;
    QString gripV;
    QString gripH;
};

QString saveArrowPng(const QString &dir, const QString &fileName, const QString &color, bool up) {
    const QString path = QDir(dir).filePath(fileName);
    if (!QFileInfo::exists(path)) {
        QImage image(18, 12, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(color));
        const qreal tip = up ? 1.0 : 11.0;
        const qreal base = up ? 11.0 : 1.0;
        painter.drawPolygon(QPolygonF({QPointF(1.0, base), QPointF(17.0, base), QPointF(9.0, tip)}));
        painter.end();
        image.save(path);
    }
    return QDir::fromNativeSeparators(path);
}

QString saveCheckPng(const QString &dir, const QString &color) {
    QString hex = color;
    hex.remove('#');
    const QString path = QDir(dir).filePath(QStringLiteral("check_%1.png").arg(hex));
    if (!QFileInfo::exists(path)) {
        QImage image(28, 28, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        QPen pen(QColor(color), 3.6);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.drawPolyline(QPolygonF({QPointF(6.0, 14.5), QPointF(11.5, 20.0), QPointF(22.0, 8.0)}));
        painter.end();
        image.save(path);
    }
    return QDir::fromNativeSeparators(path);
}

QString saveGripPng(const QString &dir, const QString &name, const QString &color, int w, int h) {
    QString hex = color;
    hex.remove('#');
    const QString path = QDir(dir).filePath(QStringLiteral("%1_%2.png").arg(name, hex));
    if (!QFileInfo::exists(path)) {
        QImage image(w * 2, h * 2, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(color));
        for (int k : {-1, 0, 1}) {
            const qreal x = w + (w > h ? k * 14.0 : 0.0);
            const qreal y = h + (h > w ? k * 14.0 : 0.0);
            painter.drawEllipse(QPointF(x, y), 3.2, 3.2);
        }
        painter.end();
        image.save(path);
    }
    return QDir::fromNativeSeparators(path);
}

IconPaths generateIconAssets(const ThemePalette &p) {
    const QString folder = QDir(QDir::tempPath()).filePath(QStringLiteral("caustic-desktop-ui"));
    QDir().mkpath(folder);
    QString mutedHex = p.textMuted; mutedHex.remove('#');
    QString strongHex = p.borderStrong; strongHex.remove('#');

    IconPaths paths;
    paths.up = saveArrowPng(folder, QStringLiteral("up_%1.png").arg(mutedHex), p.textMuted, true);
    paths.down = saveArrowPng(folder, QStringLiteral("down_%1.png").arg(mutedHex), p.textMuted, false);
    paths.upDisabled = saveArrowPng(folder, QStringLiteral("up_dis_%1.png").arg(strongHex), p.borderStrong, true);
    paths.downDisabled = saveArrowPng(folder, QStringLiteral("down_dis_%1.png").arg(strongHex), p.borderStrong, false);
    paths.check = saveCheckPng(folder, p.onPrimary);
    paths.gripV = saveGripPng(folder, QStringLiteral("grip_v"), p.borderStrong, 5, 24);
    paths.gripH = saveGripPng(folder, QStringLiteral("grip_h"), p.borderStrong, 24, 5);
    return paths;
}
} // namespace

ThemePalette themePalette(ThemeMode mode) {
    // Exact color tokens from MeshBench (/root/uni/Model-reconstruction/app/modules/theme.py)
    if (mode == ThemeMode::Dark) {
        return ThemePalette{
            QStringLiteral("#13171d"), // window
            QStringLiteral("#1b2129"), // surface
            QStringLiteral("#242c36"), // surfaceAlt
            QStringLiteral("#313c49"), // border
            QStringLiteral("#445263"), // borderStrong
            QStringLiteral("#e5eaf0"), // text
            QStringLiteral("#9ba8b6"), // textMuted
            QStringLiteral("#5d6976"), // textDisabled
            QStringLiteral("#2e9be0"), // primary
            QStringLiteral("#4aaeea"), // primaryHover
            QStringLiteral("#1f80bd"), // primaryPressed
            QStringLiteral("#ffffff"), // onPrimary
            QStringLiteral("#1f4462"), // selection
            QStringLiteral("#e5eaf0"), // selectionText
            QStringLiteral("#3cc47c"), // success
            QStringLiteral("#e5a33a"), // warning
            QStringLiteral("#ef6363"), // error
            QStringLiteral("#0f1318"), // consoleBg
            QStringLiteral("#cfd8e2"), // consoleText
            QStringLiteral("#e5eaf0"), // tooltipBg
            QStringLiteral("#13171d"), // tooltipText
        };
    }
    return ThemePalette{
        QStringLiteral("#f3f5f8"), // window
        QStringLiteral("#ffffff"), // surface
        QStringLiteral("#eef2f6"), // surfaceAlt
        QStringLiteral("#d3dbe4"), // border
        QStringLiteral("#b7c3d0"), // borderStrong
        QStringLiteral("#1b2430"), // text
        QStringLiteral("#5d6b7b"), // textMuted
        QStringLiteral("#9aa6b2"), // textDisabled
        QStringLiteral("#0a78c2"), // primary
        QStringLiteral("#0868a8"), // primaryHover
        QStringLiteral("#06548a"), // primaryPressed
        QStringLiteral("#ffffff"), // onPrimary
        QStringLiteral("#d4e9f8"), // selection
        QStringLiteral("#0b3b5c"), // selectionText
        QStringLiteral("#1d8f4e"), // success
        QStringLiteral("#b86e00"), // warning
        QStringLiteral("#c93535"), // error
        QStringLiteral("#f8fafc"), // consoleBg
        QStringLiteral("#24303d"), // consoleText
        QStringLiteral("#1b2430"), // tooltipBg
        QStringLiteral("#ffffff"), // tooltipText
    };
}

QString statusColor(ThemeMode mode, const QString &level) {
    const ThemePalette p = themePalette(mode);
    if (level == QStringLiteral("success")) return p.success;
    if (level == QStringLiteral("warning")) return p.warning;
    if (level == QStringLiteral("error")) return p.error;
    return p.text;
}

QPalette buildQPalette(const ThemePalette &p) {
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(p.window));
    pal.setColor(QPalette::WindowText, QColor(p.text));
    pal.setColor(QPalette::Base, QColor(p.surface));
    pal.setColor(QPalette::AlternateBase, QColor(p.surfaceAlt));
    pal.setColor(QPalette::Text, QColor(p.text));
    pal.setColor(QPalette::Button, QColor(p.surfaceAlt));
    pal.setColor(QPalette::ButtonText, QColor(p.text));
    pal.setColor(QPalette::Highlight, QColor(p.primary));
    pal.setColor(QPalette::HighlightedText, QColor(p.onPrimary));
    pal.setColor(QPalette::ToolTipBase, QColor(p.tooltipBg));
    pal.setColor(QPalette::ToolTipText, QColor(p.tooltipText));
    pal.setColor(QPalette::PlaceholderText, QColor(p.textMuted));
    pal.setColor(QPalette::Link, QColor(p.primary));
    pal.setColor(QPalette::Mid, QColor(p.border));
    pal.setColor(QPalette::Dark, QColor(p.borderStrong));
    pal.setColor(QPalette::Light, QColor(p.surface));
    pal.setColor(QPalette::Midlight, QColor(p.surfaceAlt));
    pal.setColor(QPalette::Shadow, QColor(p.borderStrong));
    pal.setColor(QPalette::BrightText, QColor(p.error));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText}) {
        pal.setColor(QPalette::Disabled, role, QColor(p.textDisabled));
    }
    return pal;
}

QString buildStyleSheet(const ThemePalette &p) {
    const IconPaths icons = generateIconAssets(p);
    QString qss = QStringLiteral(R"(
* { font-size: 13px; }
QWidget { color: %TEXT%; }
QMainWindow, QDialog { background-color: %WINDOW%; }
QWidget#centralwidget, QFrame#workspace { background-color: %WINDOW%; }

/* ---------- card panels ---------- */
QFrame[role="panel"] {
    background-color: %SURFACE%;
    border: 1px solid %BORDER%;
    border-radius: 10px;
}
QFrame[role="panel"] QLabel { background: transparent; }
QFrame[role="statCard"] {
    background-color: %SURFACE_ALT%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
}
QFrame[role="statCard"] QLabel { background: transparent; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }

QLabel[role="section"] {
    color: %TEXT_MUTED%;
    font-size: 11px;
    font-weight: bold;
    letter-spacing: 1px;
    padding: 8px 0 4px 0;
    border-bottom: 1px solid %BORDER%;
}
QLabel[role="section"]:hover { color: %TEXT%; }
QLabel[role="hint"] { color: %TEXT_MUTED%; font-size: 12px; }
QLabel[role="title"] { color: %TEXT%; font-size: 18px; font-weight: bold; }
QLabel[role="statLabel"] { color: %TEXT_MUTED%; font-size: 10px; font-weight: bold; letter-spacing: 0.6px; }
QLabel[role="statValue"] { color: %TEXT%; font-size: 15px; font-weight: bold; }
QLabel[role="preview"] {
    background-color: %SURFACE_ALT%;
    border: 1px dashed %BORDER_STRONG%;
    border-radius: 8px;
    color: %TEXT_MUTED%;
}

/* ---------- tabs (MeshBench style) ---------- */
QTabBar { background: transparent; border-bottom: 1px solid %BORDER%; }
QTabBar::tab {
    background: transparent;
    color: %TEXT_MUTED%;
    padding: 8px 14px;
    margin-right: 4px;
    border: none;
    border-bottom: 3px solid transparent;
    font-weight: bold;
}
QTabBar::tab:hover { color: %TEXT%; }
QTabBar::tab:selected { color: %PRIMARY%; border-bottom: 3px solid %PRIMARY%; }

/* ---------- buttons ---------- */
QPushButton {
    background-color: %SURFACE_ALT%;
    color: %TEXT%;
    border: 1px solid %BORDER%;
    border-radius: 7px;
    padding: 6px 12px;
    font-weight: bold;
}
QPushButton:hover { border-color: %PRIMARY%; color: %PRIMARY%; }
QPushButton:pressed { background-color: %SELECTION%; }
QPushButton:disabled {
    color: %TEXT_DISABLED%;
    border-color: %BORDER%;
    background-color: %SURFACE_ALT%;
}
QPushButton[variant="primary"] {
    background-color: %PRIMARY%;
    color: %ON_PRIMARY%;
    border: none;
}
QPushButton[variant="primary"]:hover {
    background-color: %PRIMARY_HOVER%;
    color: %ON_PRIMARY%;
}
QPushButton[variant="primary"]:pressed { background-color: %PRIMARY_PRESSED%; }
QPushButton[variant="primary"]:disabled {
    background-color: %BORDER%;
    color: %TEXT_DISABLED%;
}
QPushButton[variant="danger"] { color: %ERROR%; border-color: %ERROR%; }
QPushButton[variant="danger"]:hover { background-color: %ERROR%; color: %ON_PRIMARY%; }
QPushButton[variant="danger"]:disabled { color: %TEXT_DISABLED%; border-color: %BORDER%; }
QPushButton[variant="link"] {
    background: transparent;
    border: none;
    color: %PRIMARY%;
    font-weight: normal;
    padding: 2px 4px;
    text-decoration: underline;
}

/* ---------- splitters ---------- */
QSplitter::handle { background: transparent; }
QSplitter::handle:horizontal { image: url(%GRIP_V%); }
QSplitter::handle:vertical { image: url(%GRIP_H%); }
QSplitter::handle:hover { background-color: %SELECTION%; }
QSplitter::handle:pressed { background-color: %PRIMARY%; }

/* ---------- inputs ---------- */
QSpinBox, QDoubleSpinBox, QLineEdit, QComboBox {
    background-color: %SURFACE%;
    color: %TEXT%;
    border: 1px solid %BORDER_STRONG%;
    border-radius: 6px;
    padding: 4px 8px;
    min-height: 22px;
    selection-background-color: %PRIMARY%;
    selection-color: %ON_PRIMARY%;
}
QSpinBox:focus, QDoubleSpinBox:focus, QLineEdit:focus, QComboBox:focus {
    border: 1px solid %PRIMARY%;
}
QSpinBox:disabled, QDoubleSpinBox:disabled, QLineEdit:disabled, QComboBox:disabled {
    color: %TEXT_DISABLED%;
    background-color: %SURFACE_ALT%;
}
QAbstractSpinBox { padding-right: 20px; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button {
    subcontrol-origin: border; width: 20px; border: none; background: transparent;
}
QAbstractSpinBox::up-button { subcontrol-position: top right; }
QAbstractSpinBox::down-button { subcontrol-position: bottom right; }
QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background: %SURFACE_ALT%; }
QAbstractSpinBox::up-arrow { image: url(%UP%); width: 9px; height: 6px; }
QAbstractSpinBox::down-arrow { image: url(%DOWN%); width: 9px; height: 6px; }
QAbstractSpinBox::up-arrow:disabled { image: url(%UP_DIS%); }
QAbstractSpinBox::down-arrow:disabled { image: url(%DOWN_DIS%); }
QComboBox { padding-right: 24px; }
QComboBox::drop-down {
    subcontrol-origin: padding; subcontrol-position: center right; width: 24px; border: none;
}
QComboBox::down-arrow { image: url(%DOWN%); width: 9px; height: 6px; }
QComboBox::down-arrow:disabled { image: url(%DOWN_DIS%); }
QComboBox QAbstractItemView {
    background-color: %SURFACE%;
    color: %TEXT%;
    border: 1px solid %BORDER_STRONG%;
    selection-background-color: %SELECTION%;
    selection-color: %SELECTION_TEXT%;
}
QCheckBox { spacing: 8px; background: transparent; }
QCheckBox::indicator {
    width: 14px; height: 14px; border-radius: 4px;
    border: 1px solid %BORDER_STRONG%;
    background-color: %SURFACE%;
}
QCheckBox::indicator:hover { border-color: %PRIMARY%; }
QCheckBox::indicator:checked {
    background-color: %PRIMARY%;
    border-color: %PRIMARY%;
    image: url(%CHECK%);
}

/* ---------- console ---------- */
QTextEdit#solverLog {
    background-color: %CONSOLE_BG%;
    color: %CONSOLE_TEXT%;
    border: 1px solid %BORDER%;
    border-radius: 8px;
    font-family: "DejaVu Sans Mono", Consolas, Menlo, monospace;
    font-size: 12px;
    padding: 6px;
}

/* ---------- menus / status bar / tooltips ---------- */
QMenuBar { background-color: %SURFACE%; border-bottom: 1px solid %BORDER%; }
QMenuBar::item { padding: 6px 12px; background: transparent; }
QMenuBar::item:selected { background-color: %SELECTION%; color: %SELECTION_TEXT%; border-radius: 4px; }
QMenu { background-color: %SURFACE%; border: 1px solid %BORDER%; padding: 4px; }
QMenu::item { padding: 6px 24px; border-radius: 4px; }
QMenu::item:selected { background-color: %SELECTION%; color: %SELECTION_TEXT%; }
QMenu::separator { height: 1px; background: %BORDER%; margin: 4px 8px; }
QStatusBar { background-color: %SURFACE%; border-top: 1px solid %BORDER%; color: %TEXT_MUTED%; }
QStatusBar QLabel { color: %TEXT_MUTED%; padding: 0 8px; }
QToolTip {
    background-color: %TOOLTIP_BG%;
    color: %TOOLTIP_TEXT%;
    border: none;
    padding: 6px 8px;
    border-radius: 4px;
}

/* ---------- scroll bars ---------- */
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: %BORDER_STRONG%; border-radius: 4px; min-height: 30px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: %BORDER_STRONG%; border-radius: 4px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)");

    qss.replace(QStringLiteral("%WINDOW%"), p.window);
    qss.replace(QStringLiteral("%SURFACE%"), p.surface);
    qss.replace(QStringLiteral("%SURFACE_ALT%"), p.surfaceAlt);
    qss.replace(QStringLiteral("%BORDER%"), p.border);
    qss.replace(QStringLiteral("%BORDER_STRONG%"), p.borderStrong);
    qss.replace(QStringLiteral("%TEXT%"), p.text);
    qss.replace(QStringLiteral("%TEXT_MUTED%"), p.textMuted);
    qss.replace(QStringLiteral("%TEXT_DISABLED%"), p.textDisabled);
    qss.replace(QStringLiteral("%PRIMARY%"), p.primary);
    qss.replace(QStringLiteral("%PRIMARY_HOVER%"), p.primaryHover);
    qss.replace(QStringLiteral("%PRIMARY_PRESSED%"), p.primaryPressed);
    qss.replace(QStringLiteral("%ON_PRIMARY%"), p.onPrimary);
    qss.replace(QStringLiteral("%SELECTION%"), p.selection);
    qss.replace(QStringLiteral("%SELECTION_TEXT%"), p.selectionText);
    qss.replace(QStringLiteral("%ERROR%"), p.error);
    qss.replace(QStringLiteral("%CONSOLE_BG%"), p.consoleBg);
    qss.replace(QStringLiteral("%CONSOLE_TEXT%"), p.consoleText);
    qss.replace(QStringLiteral("%TOOLTIP_BG%"), p.tooltipBg);
    qss.replace(QStringLiteral("%TOOLTIP_TEXT%"), p.tooltipText);
    qss.replace(QStringLiteral("%UP%"), icons.up);
    qss.replace(QStringLiteral("%DOWN%"), icons.down);
    qss.replace(QStringLiteral("%UP_DIS%"), icons.upDisabled);
    qss.replace(QStringLiteral("%DOWN_DIS%"), icons.downDisabled);
    qss.replace(QStringLiteral("%CHECK%"), icons.check);
    qss.replace(QStringLiteral("%GRIP_V%"), icons.gripV);
    qss.replace(QStringLiteral("%GRIP_H%"), icons.gripH);
    return qss;
}

ThemePalette applyTheme(QApplication *app, ThemeMode mode) {
    const ThemePalette p = themePalette(mode);
    if (app) {
        app->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
        app->setPalette(buildQPalette(p));
        app->setStyleSheet(buildStyleSheet(p));
    }
    return p;
}

ThemePalette applyTheme(QWidget *widget, ThemeMode mode) {
    const ThemePalette p = themePalette(mode);
    if (widget) {
        widget->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
        widget->setPalette(buildQPalette(p));
        widget->setStyleSheet(buildStyleSheet(p));
    }
    return p;
}
