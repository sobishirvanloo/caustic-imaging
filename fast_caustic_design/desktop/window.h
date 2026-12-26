#pragma once
#include <QMainWindow>
#include <QProcess>
#include <QString>
#include "design.h"
#include "materials.h"
#include "theme.h"
#include "zemax_export.h"

class QAction;
class QCloseEvent;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QSplitter;
class QTabBar;
class QTextEdit;
class QVBoxLayout;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString &solverPath, const QString &runsRoot,
                        const QString &samplesRoot, QWidget *parent = nullptr);
    bool saveModel(const QString &destination);
    bool saveFile(const QString &sourcePath, const QString &destination, const QString &okMessage);
    ThemeMode themeMode() const { return themeMode_; }
    void setThemeMode(ThemeMode mode, bool persist = true);
protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
private:
    void startDesign();
    void appendOutput();
    void finished(int code, QProcess::ExitStatus status);
    void updatePreview(const QString &path);
    void adaptLensSizeToImage(const QString &path);
    void updateOpticalReadout();
    void rebuildMaterialList(const QString &selectName = {});
    void applySelectedMaterial();
    void importZemaxCatalog();
    void addCustomMaterial();
    void exportZemaxProject();
    void chooseImage(QLineEdit *field);
    QWidget *addCollapsibleSection(QVBoxLayout *parentLayout, const QString &title, QWidget *body, bool startCollapsed = false);

    QString solverPath_;
    QString runsRoot_;
    QString customMaterialsPath_;
    QString currentDir_;
    QString outputPath_;
    QString stlPath_;
    QString datPath_;
    QString previewPath_;
    DesignSettings lastSettings_;
    double lastAbbe_ = 45.0;
    QString lastCatalog_;
    ThemeMode themeMode_ = ThemeMode::Light;
    QVector<OpticalMaterial> materials_;
    QVector<OpticalMaterial> customMaterials_;
    bool cancelRequested_ = false;

    QAction *darkModeAction_ = nullptr;
    QPushButton *themeToggleBtn_ = nullptr;
    QSplitter *mainSplit_ = nullptr;
    QSplitter *verticalSplit_ = nullptr;
    QProcess *process_ = nullptr;

    QLineEdit *target_ = nullptr;
    QLineEdit *source_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *resultPath_ = nullptr;
    QLabel *fNumberLabel_ = nullptr;
    QLabel *materialInfo_ = nullptr;
    QLabel *statAperture_ = nullptr;
    QLabel *statOptics_ = nullptr;
    QLabel *statMaterial_ = nullptr;
    QTextEdit *log_ = nullptr;

    QSpinBox *resolution_ = nullptr;
    QSpinBox *iterations_ = nullptr;
    QSpinBox *outerIterations_ = nullptr;
    QDoubleSpinBox *focal_ = nullptr;
    QDoubleSpinBox *thickness_ = nullptr;
    QDoubleSpinBox *lensWidth_ = nullptr;
    QDoubleSpinBox *lensHeight_ = nullptr;
    QDoubleSpinBox *ior_ = nullptr;
    QDoubleSpinBox *wavelength_ = nullptr;
    QDoubleSpinBox *srcDist_ = nullptr;
    QDoubleSpinBox *trgWidth_ = nullptr;
    QDoubleSpinBox *trgHeight_ = nullptr;
    QDoubleSpinBox *trgOffX_ = nullptr;
    QDoubleSpinBox *trgOffY_ = nullptr;
    QDoubleSpinBox *reflectAngle_ = nullptr;
    QDoubleSpinBox *reflectAzimuth_ = nullptr;
    QTabBar *modeTabs_ = nullptr;
    QWidget *refractiveSection_ = nullptr;
    QWidget *reflectiveSection_ = nullptr;
    QComboBox *shape_ = nullptr;
    QComboBox *material_ = nullptr;
    QDoubleSpinBox *contrast_ = nullptr;
    QComboBox *imageSize_ = nullptr;
    QComboBox *previewMode_ = nullptr;

    QPushButton *run_ = nullptr;
    QPushButton *cancel_ = nullptr;
    QPushButton *save_ = nullptr;
    QPushButton *saveStl_ = nullptr;
    QPushButton *saveDat_ = nullptr;
    QPushButton *exportZemax_ = nullptr;
};
