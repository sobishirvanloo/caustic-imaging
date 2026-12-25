#pragma once
#include <QPalette>
#include <QString>

class QApplication;
class QWidget;

enum class ThemeMode {
    Light,
    Dark
};

struct ThemePalette {
    QString window;
    QString surface;
    QString surfaceAlt;
    QString border;
    QString borderStrong;
    QString text;
    QString textMuted;
    QString textDisabled;
    QString primary;
    QString primaryHover;
    QString primaryPressed;
    QString onPrimary;
    QString selection;
    QString selectionText;
    QString success;
    QString warning;
    QString error;
    QString consoleBg;
    QString consoleText;
    QString tooltipBg;
    QString tooltipText;
};

ThemePalette themePalette(ThemeMode mode);
QPalette buildQPalette(const ThemePalette &p);
QString buildStyleSheet(const ThemePalette &p);
ThemePalette applyTheme(QApplication *app, ThemeMode mode);
ThemePalette applyTheme(QWidget *widget, ThemeMode mode);
QString statusColor(ThemeMode mode, const QString &level);
