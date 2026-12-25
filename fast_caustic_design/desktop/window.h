#pragma once
#include <QMainWindow>
#include <QProcess>
#include <QString>
#include "design.h"
#include "materials.h"

class QLineEdit;
class QLabel;
class QPushButton;
class QTextEdit;
class QSpinBox;
class QDoubleSpinBox;
class QComboBox;
class QCloseEvent;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString &solverPath, const QString &runsRoot,
                        const QString &samplesRoot, QWidget *parent = nullptr);
    bool saveModel(const QString &destination);
    bool saveFile(const QString &sourcePath, const QString &destination, const QString &okMessage);
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void startDesign();
    void appendOutput();
    void finished(int code, QProcess::ExitStatus status);
    void updatePreview(const QString &path);
    void updateOpticalReadout();
    void rebuildMaterialList(const QString &selectName = {});
    void applySelectedMaterial();
    void importZemaxCatalog();
    void addCustomMaterial();
    void chooseImage(QLineEdit *field);
    QString solverPath_;
    QString runsRoot_;
    QString customMaterialsPath_;
    QString currentDir_;
    QString outputPath_;
    QString stlPath_;
    QString datPath_;
    QVector<OpticalMaterial> materials_;
    QVector<OpticalMaterial> customMaterials_;
    bool cancelRequested_ = false;
    QProcess *process_ = nullptr;
    QLineEdit *target_ = nullptr;
    QLineEdit *source_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *resultPath_ = nullptr;
    QLabel *fNumberLabel_ = nullptr;
    QLabel *materialInfo_ = nullptr;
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
    QComboBox *shape_ = nullptr;
    QComboBox *material_ = nullptr;
    QDoubleSpinBox *contrast_ = nullptr;
    QComboBox *imageSize_ = nullptr;
    QPushButton *run_ = nullptr;
    QPushButton *cancel_ = nullptr;
    QPushButton *save_ = nullptr;
    QPushButton *saveStl_ = nullptr;
    QPushButton *saveDat_ = nullptr;
};
