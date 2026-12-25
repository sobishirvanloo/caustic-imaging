#include "window.h"
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSaveFile>
#include <QSpinBox>
#include <QTextCursor>
#include <QTextEdit>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif

namespace {
QPushButton *button(const QString &text, const QString &name = {}) {
    auto *b = new QPushButton(text);
    if (!name.isEmpty()) b->setObjectName(name);
    b->setMinimumHeight(38);
    return b;
}
QGroupBox *group(const QString &title, QVBoxLayout **contents) {
    auto *box = new QGroupBox(title);
    *contents = new QVBoxLayout(box);
    (*contents)->setSpacing(12);
    return box;
}
}

MainWindow::MainWindow(const QString &solverPath, const QString &runsRoot,
                       const QString &samplesRoot, QWidget *parent)
    : QMainWindow(parent), solverPath_(solverPath), runsRoot_(runsRoot) {
    customMaterialsPath_ = QDir(QFileInfo(runsRoot_).absolutePath()).filePath(QStringLiteral("custom_materials.json"));
    materials_ = builtinMaterials();
    customMaterials_ = loadCustomMaterials(customMaterialsPath_);
    for (const auto &m : customMaterials_) materials_.push_back(m);
    setWindowTitle(QStringLiteral("Caustic Lens Designer"));
    setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
    setMinimumSize(850, 620);
    resize(1120, 760);
    setLayoutDirection(Qt::LeftToRight);
    setStyleSheet(QStringLiteral(R"(
        QMainWindow { background: #f3f6f3; color: #20352e; }
        QGroupBox { background: white; border: 1px solid #d9e3db; border-radius: 10px;
                    margin-top: 0; padding: 30px 12px 12px; font-weight: 600; }
        QGroupBox::title { subcontrol-origin: border; subcontrol-position: top left;
                           left: 18px; top: 8px; padding: 2px 5px; background: white; }
        QLabel { color: #20352e; }
        QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextEdit {
            border: 1px solid #cbd7ce; border-radius: 5px; padding: 6px; background: #fff; color: #20352e; }
        QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus { border-color: #18755f; }
        QPushButton { border: 1px solid #bbd0c1; border-radius: 6px; padding: 6px 12px;
                      background: #eaf2eb; color: #20352e; }
        QPushButton:hover { background: #dae9dc; }
        QPushButton:disabled { color: #85928a; background: #f2f4f2; }
        QPushButton#runButton { background: #146b58; color: white; border-color: #146b58; font-weight: 600; }
        QPushButton#runButton:hover { background: #0d5647; }
    )"));
    auto *body = new QWidget(this);
    setCentralWidget(body);
    auto *outer = new QVBoxLayout(body);
    outer->setContentsMargins(20, 16, 20, 16);
    auto *heading = new QLabel(QStringLiteral("Caustic Lens Design"));
    QFont headingFont = heading->font();
    headingFont.setPointSize(17);
    headingFont.setBold(true);
    heading->setFont(headingFont);
    outer->addWidget(heading);
    auto *subtitle = new QLabel(QStringLiteral("Choose a target image, run the local solver, and save the OBJ model. No browser or server required."));
    subtitle->setWordWrap(true);
    outer->addWidget(subtitle);
    auto *columns = new QHBoxLayout();
    columns->setSpacing(16);
    outer->addLayout(columns, 1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *inputPanel = new QWidget;
    auto *inputLayout = new QVBoxLayout(inputPanel);
    inputLayout->setContentsMargins(0, 4, 0, 4);
    inputLayout->setSpacing(15);
    scroll->setWidget(inputPanel);
    auto *controls = new QWidget;
    auto *controlColumn = new QVBoxLayout(controls);
    controlColumn->setContentsMargins(0, 0, 0, 0);
    controlColumn->addWidget(scroll, 1);
    columns->addWidget(controls, 5);

    QVBoxLayout *imageLayout;
    inputLayout->addWidget(group(QStringLiteral("1 · Target pattern"), &imageLayout));
    auto *targetRow = new QHBoxLayout();
    target_ = new QLineEdit;
    target_->setObjectName("targetPath");
    target_->setPlaceholderText(QStringLiteral("Square PNG, JPG or WebP image"));
    targetRow->addWidget(target_, 1);
    auto *browse = button(QStringLiteral("Choose image"));
    targetRow->addWidget(browse);
    imageLayout->addLayout(targetRow);
    connect(browse, &QPushButton::clicked, this, [this] { chooseImage(target_); });
    connect(target_, &QLineEdit::textChanged, this, [this](const QString &path) { updatePreview(path); });
    auto *samples = new QHBoxLayout;
    samples->addWidget(new QLabel(QStringLiteral("Sample images:")));
    for (const auto &item : {qMakePair(QStringLiteral("Ring"), QStringLiteral("ring.png")),
                             qMakePair(QStringLiteral("Einstein"), QStringLiteral("einstein.png"))}) {
        auto *sample = button(item.first);
        const QString path = QDir(samplesRoot).filePath(item.second);
        sample->setEnabled(QFileInfo::exists(path));
        connect(sample, &QPushButton::clicked, this, [this, path] { target_->setText(path); });
        samples->addWidget(sample);
    }
    samples->addStretch();
    imageLayout->addLayout(samples);
    preview_ = new QLabel(QStringLiteral("Image preview"));
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumHeight(175);
    preview_->setStyleSheet(QStringLiteral("background:#f0f4f0;border:1px dashed #c9d5cb;border-radius:5px;"));
    imageLayout->addWidget(preview_);

    QVBoxLayout *sourceLayout;
    inputLayout->addWidget(group(QStringLiteral("2 · Source distribution (optional)"), &sourceLayout));
    auto *sourceRow = new QHBoxLayout;
    source_ = new QLineEdit;
    source_->setObjectName("sourcePath");
    source_->setPlaceholderText(QStringLiteral("Empty = uniform source with parallel illumination"));
    sourceRow->addWidget(source_, 1);
    auto *sourceBrowse = button(QStringLiteral("Browse"));
    sourceRow->addWidget(sourceBrowse);
    auto *clearSource = button(QStringLiteral("Clear"));
    sourceRow->addWidget(clearSource);
    sourceLayout->addLayout(sourceRow);
    connect(sourceBrowse, &QPushButton::clicked, this, [this] { chooseImage(source_); });
    connect(clearSource, &QPushButton::clicked, source_, &QLineEdit::clear);
    auto *sourceNote = new QLabel(QStringLiteral("This image changes only the spatial intensity of the source, not the direction of light."));
    sourceNote->setWordWrap(true);
    sourceLayout->addWidget(sourceNote);

    QVBoxLayout *settingsLayout;
    inputLayout->addWidget(group(QStringLiteral("3 · Optical geometry and solver settings (mm)"), &settingsLayout));
    auto *fields = new QFormLayout;
    fields->setSpacing(10);
    imageSize_ = new QComboBox;
    for (int size : {64, 128, 256, 512}) imageSize_->addItem(QString::number(size) + QStringLiteral(" × ") + QString::number(size) + QStringLiteral(" px"), size);
    imageSize_->setCurrentIndex(1);
    fields->addRow(QStringLiteral("Computation image size (px)"), imageSize_);
    resolution_ = new QSpinBox;
    resolution_->setObjectName("resolution");
    resolution_->setRange(8, 512);
    resolution_->setValue(64);
    resolution_->setSuffix(QStringLiteral(" verts"));
    fields->addRow(QStringLiteral("Lens mesh resolution (per side)"), resolution_);
    shape_ = new QComboBox;
    shape_->setObjectName("lensShape");
    shape_->addItem(QStringLiteral("Rectangle"), QStringLiteral("rect"));
    shape_->addItem(QStringLiteral("Circle / Ellipse"), QStringLiteral("circle"));
    fields->addRow(QStringLiteral("Lens frame shape"), shape_);
    lensWidth_ = new QDoubleSpinBox;
    lensWidth_->setObjectName("lensWidth");
    lensWidth_->setRange(0.1, 10000.0);
    lensWidth_->setDecimals(3);
    lensWidth_->setSingleStep(1.0);
    lensWidth_->setValue(50.0);
    lensWidth_->setSuffix(QStringLiteral(" mm"));
    lensWidth_->setToolTip(QStringLiteral("Lens width (or diameter for a circle) in millimeters."));
    fields->addRow(QStringLiteral("Lens width / diameter (mm)"), lensWidth_);
    lensHeight_ = new QDoubleSpinBox;
    lensHeight_->setObjectName("lensHeight");
    lensHeight_->setRange(0.1, 10000.0);
    lensHeight_->setDecimals(3);
    lensHeight_->setSingleStep(1.0);
    lensHeight_->setValue(50.0);
    lensHeight_->setSuffix(QStringLiteral(" mm"));
    lensHeight_->setToolTip(QStringLiteral("Lens height in mm (equal to width for a circle; different for an ellipse)."));
    fields->addRow(QStringLiteral("Lens height (mm)"), lensHeight_);
    thickness_ = new QDoubleSpinBox;
    thickness_->setRange(0.05, 500.0);
    thickness_->setDecimals(3);
    thickness_->setSingleStep(0.5);
    thickness_->setValue(5.0);
    thickness_->setSuffix(QStringLiteral(" mm"));
    fields->addRow(QStringLiteral("Minimum lens thickness (mm)"), thickness_);
    focal_ = new QDoubleSpinBox;
    focal_->setObjectName("focalLength");
    focal_->setRange(0.2, 100000.0);
    focal_->setDecimals(3);
    focal_->setSingleStep(5.0);
    focal_->setValue(100.0);
    focal_->setSuffix(QStringLiteral(" mm"));
    focal_->setToolTip(QStringLiteral("Focal length / projection screen distance f in millimeters."));
    fields->addRow(QStringLiteral("Focal length / screen distance f (mm)"), focal_);
    fNumberLabel_ = new QLabel(QStringLiteral("f/2.00"));
    fNumberLabel_->setObjectName("fNumberLabel");
    fields->addRow(QStringLiteral("Effective f-number (f/#)"), fNumberLabel_);
    wavelength_ = new QDoubleSpinBox;
    wavelength_->setObjectName("wavelengthNm");
    wavelength_->setRange(150.0, 20000.0);
    wavelength_->setDecimals(1);
    wavelength_->setSingleStep(10.0);
    wavelength_->setValue(587.6);
    wavelength_->setSuffix(QStringLiteral(" nm"));
    wavelength_->setToolTip(QStringLiteral("Design wavelength in nanometers (e.g. 532 nm green laser, 587.6 nm d-line, 632.8 nm He-Ne)."));
    fields->addRow(QStringLiteral("Design wavelength (nm)"), wavelength_);
    material_ = new QComboBox;
    material_->setObjectName("materialPreset");
    material_->setMinimumWidth(180);
    fields->addRow(QStringLiteral("Lens material (Zemax)"), material_);
    auto *matButtons = new QHBoxLayout;
    auto *importAgfBtn = button(QStringLiteral("Import Zemax .AGF…"), QStringLiteral("importAgfButton"));
    importAgfBtn->setMinimumHeight(30);
    importAgfBtn->setToolTip(QStringLiteral("Load any Zemax OpticStudio .AGF glass catalog (SCHOTT, OHARA, HOYA, CDGM, etc.)."));
    auto *addCustomBtn = button(QStringLiteral("Add custom…"), QStringLiteral("addCustomMaterialButton"));
    addCustomBtn->setMinimumHeight(30);
    addCustomBtn->setToolTip(QStringLiteral("Create and save a custom material with name, n_d, and Abbe number V_d."));
    matButtons->addWidget(importAgfBtn);
    matButtons->addWidget(addCustomBtn);
    fields->addRow(QString(), matButtons);
    materialInfo_ = new QLabel;
    materialInfo_->setObjectName("materialInfo");
    materialInfo_->setWordWrap(true);
    materialInfo_->setStyleSheet(QStringLiteral("color:#4e635a; font-weight:400; font-size:11px;"));
    fields->addRow(QString(), materialInfo_);
    ior_ = new QDoubleSpinBox;
    ior_->setObjectName("refractiveIndex");
    ior_->setRange(1.01, 5.0);
    ior_->setDecimals(5);
    ior_->setSingleStep(0.01);
    ior_->setValue(1.5400);
    ior_->setToolTip(QStringLiteral("Dimensionless refractive index n(lambda) computed from the selected material or entered manually."));
    fields->addRow(QStringLiteral("Refractive index n (unitless)"), ior_);
    srcDist_ = new QDoubleSpinBox;
    srcDist_->setObjectName("sourceDistance");
    srcDist_->setRange(0.0, 100000.0);
    srcDist_->setDecimals(3);
    srcDist_->setSingleStep(10.0);
    srcDist_->setValue(0.0);
    srcDist_->setSuffix(QStringLiteral(" mm"));
    srcDist_->setSpecialValueText(QStringLiteral("Infinity (collimated)"));
    srcDist_->setToolTip(QStringLiteral("Distance from the point light source to the lens (0 = collimated parallel rays)."));
    fields->addRow(QStringLiteral("Source distance (mm)"), srcDist_);
    trgWidth_ = new QDoubleSpinBox;
    trgWidth_->setObjectName("targetWidth");
    trgWidth_->setRange(0.1, 50000.0);
    trgWidth_->setDecimals(3);
    trgWidth_->setSingleStep(5.0);
    trgWidth_->setValue(50.0);
    trgWidth_->setSuffix(QStringLiteral(" mm"));
    fields->addRow(QStringLiteral("Target pattern width (mm)"), trgWidth_);
    trgHeight_ = new QDoubleSpinBox;
    trgHeight_->setObjectName("targetHeight");
    trgHeight_->setRange(0.1, 50000.0);
    trgHeight_->setDecimals(3);
    trgHeight_->setSingleStep(5.0);
    trgHeight_->setValue(50.0);
    trgHeight_->setSuffix(QStringLiteral(" mm"));
    fields->addRow(QStringLiteral("Target pattern height (mm)"), trgHeight_);
    trgOffX_ = new QDoubleSpinBox;
    trgOffX_->setObjectName("targetOffsetX");
    trgOffX_->setRange(-50000.0, 50000.0);
    trgOffX_->setDecimals(3);
    trgOffX_->setSingleStep(1.0);
    trgOffX_->setValue(0.0);
    trgOffX_->setSuffix(QStringLiteral(" mm"));
    fields->addRow(QStringLiteral("Target X offset (mm)"), trgOffX_);
    trgOffY_ = new QDoubleSpinBox;
    trgOffY_->setObjectName("targetOffsetY");
    trgOffY_->setRange(-50000.0, 50000.0);
    trgOffY_->setDecimals(3);
    trgOffY_->setSingleStep(1.0);
    trgOffY_->setValue(0.0);
    trgOffY_->setSuffix(QStringLiteral(" mm"));
    fields->addRow(QStringLiteral("Target Y offset (mm)"), trgOffY_);
    outerIterations_ = new QSpinBox;
    outerIterations_->setObjectName("outerIterations");
    outerIterations_->setRange(1, 50);
    outerIterations_->setValue(10);
    outerIterations_->setSuffix(QStringLiteral(" iter"));
    fields->addRow(QStringLiteral("Outer surface iterations"), outerIterations_);
    iterations_ = new QSpinBox;
    iterations_->setObjectName("iterations");
    iterations_->setRange(10, 2000);
    iterations_->setValue(200);
    iterations_->setSuffix(QStringLiteral(" iter"));
    fields->addRow(QStringLiteral("Max OT solver iterations"), iterations_);
    contrast_ = new QDoubleSpinBox;
    contrast_->setRange(2, 10000);
    contrast_->setDecimals(1);
    contrast_->setValue(200);
    contrast_->setToolTip(QStringLiteral("Maximum allowed brightness ratio (unitless) in the target density."));
    fields->addRow(QStringLiteral("Brightness ratio limit (unitless)"), contrast_);
    settingsLayout->addLayout(fields);

    connect(focal_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { updateOpticalReadout(); });
    connect(lensWidth_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { updateOpticalReadout(); });
    connect(lensHeight_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { updateOpticalReadout(); });
    connect(material_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { applySelectedMaterial(); });
    connect(wavelength_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { applySelectedMaterial(); });
    connect(importAgfBtn, &QPushButton::clicked, this, [this] { importZemaxCatalog(); });
    connect(addCustomBtn, &QPushButton::clicked, this, [this] { addCustomMaterial(); });
    connect(ior_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] {
        if (material_->currentData().toInt() >= 0) {
            material_->blockSignals(true);
            material_->setCurrentIndex(material_->count() - 1);
            material_->blockSignals(false);
            materialInfo_->setText(QStringLiteral("Manual refractive index override (custom n)."));
            materialInfo_->setStyleSheet(QStringLiteral("color:#4e635a; font-weight:400; font-size:11px;"));
        }
    });
    rebuildMaterialList(QStringLiteral("SLA_CLEAR"));
    updateOpticalReadout();
    run_ = button(QStringLiteral("Build lens model"), QStringLiteral("runButton"));
    run_->setMinimumHeight(46);
    controlColumn->addWidget(run_);
    connect(run_, &QPushButton::clicked, this, &MainWindow::startDesign);
    inputLayout->addStretch();

    QVBoxLayout *results;
    auto *resultsBox = group(QStringLiteral("4 · Status and output"), &results);
    columns->addWidget(resultsBox, 4);
    status_ = new QLabel(QStringLiteral("Choose a target image to begin."));
    status_->setObjectName("runStatus");
    status_->setWordWrap(true);
    status_->setMinimumHeight(65);
    results->addWidget(status_);
    resultPath_ = new QLabel;
    resultPath_->setWordWrap(true);
    resultPath_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    results->addWidget(resultPath_);
    auto *actions = new QHBoxLayout;
    save_ = button(QStringLiteral("Save OBJ"));
    save_->setToolTip(QStringLiteral("Save centered solid OBJ (mm) for CAD / Zemax Non-Sequential mode."));
    save_->setEnabled(false);
    actions->addWidget(save_);
    connect(save_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save OBJ model"),
                                                          QDir::homePath() + "/caustic-lens.obj", QStringLiteral("OBJ (*.obj)"),
                                                          nullptr, QFileDialog::DontUseNativeDialog);
        if (!path.isEmpty() && !saveModel(path)) QMessageBox::warning(this, QStringLiteral("Save error"), status_->text());
    });
    saveStl_ = button(QStringLiteral("Save STL (Zemax)"));
    saveStl_->setObjectName("saveStlButton");
    saveStl_->setToolTip(QStringLiteral("Save watertight binary STL (mm) for Zemax CAD Part: STL import."));
    saveStl_->setEnabled(false);
    actions->addWidget(saveStl_);
    connect(saveStl_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save Zemax STL"),
                                                          QDir::homePath() + "/caustic-lens.stl", QStringLiteral("STL (*.stl)"),
                                                          nullptr, QFileDialog::DontUseNativeDialog);
        if (!path.isEmpty() && !saveFile(stlPath_, path, QStringLiteral("Zemax STL model saved.")))
            QMessageBox::warning(this, QStringLiteral("Save error"), status_->text());
    });
    saveDat_ = button(QStringLiteral("Save Grid Sag (.DAT)"));
    saveDat_->setObjectName("saveDatButton");
    saveDat_->setToolTip(QStringLiteral("Save Zemax Sequential Mode Grid Sag .DAT file (units: mm)."));
    saveDat_->setEnabled(false);
    actions->addWidget(saveDat_);
    connect(saveDat_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save Zemax Grid Sag"),
                                                          QDir::homePath() + "/caustic-lens-grid-sag.dat", QStringLiteral("Zemax Grid Sag (*.dat *.DAT)"),
                                                          nullptr, QFileDialog::DontUseNativeDialog);
        if (!path.isEmpty() && !saveFile(datPath_, path, QStringLiteral("Zemax Grid Sag (.DAT) saved.")))
            QMessageBox::warning(this, QStringLiteral("Save error"), status_->text());
    });
    cancel_ = button(QStringLiteral("Stop calculation"));
    cancel_->setEnabled(false);
#ifdef Q_OS_UNIX
    if (::kill(::getpid(), 0) != 0) {
        cancel_->hide();
        cancel_->setToolTip(QStringLiteral("This environment does not allow stopping the solver process."));
    }
#endif
    actions->addWidget(cancel_);
    results->addLayout(actions);
    connect(cancel_, &QPushButton::clicked, this, [this] {
        if (process_ && process_->state() != QProcess::NotRunning) {
            cancelRequested_ = true;
            cancel_->setEnabled(false);
            status_->setText(QStringLiteral("Stop request sent…"));
            process_->terminate();
            QTimer::singleShot(2000, this, [this] {
                if (process_ && process_->state() != QProcess::NotRunning && cancelRequested_) process_->kill();
            });
            QTimer::singleShot(4000, this, [this] {
                if (process_ && process_->state() != QProcess::NotRunning && cancelRequested_)
                    status_->setText(QStringLiteral("Unable to stop the solver in this environment; wait for it to finish."));
            });
        }
    });
    log_ = new QTextEdit;
    log_->setObjectName("solverLog");
    log_->setReadOnly(true);
    log_->setLayoutDirection(Qt::LeftToRight);
    log_->setPlaceholderText(QStringLiteral("Solver log appears here."));
    QFont mono = log_->font();
    mono.setFamilies({QStringLiteral("DejaVu Sans Mono"), QStringLiteral("Consolas"), QStringLiteral("monospace")});
    mono.setPointSize(9);
    log_->setFont(mono);
    results->addWidget(log_, 1);
    auto *caution = new QLabel(QStringLiteral("Note: This is a prototype. Check lens thickness and optical quality with ray tracing before fabrication."));
    caution->setWordWrap(true);
    caution->setStyleSheet(QStringLiteral("color:#6a6752;"));
    results->addWidget(caution);
    process_ = new QProcess(this);
    process_->setProcessChannelMode(QProcess::MergedChannels);
    connect(process_, &QProcess::readyReadStandardOutput, this, &MainWindow::appendOutput);
    connect(process_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, &MainWindow::finished);
    connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("Could not start the solver: ") + process_->errorString());
            run_->setEnabled(true);
            cancel_->setEnabled(false);
        }
    });
}

void MainWindow::chooseImage(QLineEdit *field) {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Choose a square image"),
                                                     QDir::homePath(), QStringLiteral("Images (*.png *.jpg *.jpeg *.webp *.bmp)"),
                                                     nullptr, QFileDialog::DontUseNativeDialog);
    if (!path.isEmpty()) field->setText(path);
}

void MainWindow::updatePreview(const QString &path) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QImage image = reader.read();
    if (image.isNull()) {
        preview_->setPixmap(QPixmap());
        preview_->setText(QStringLiteral("Image preview"));
        return;
    }
    preview_->setText(QString());
    preview_->setPixmap(QPixmap::fromImage(image.scaled(290, 175, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}

void MainWindow::updateOpticalReadout() {
    const double aperture = qMin(lensWidth_->value(), lensHeight_->value());
    if (aperture > 0.0 && focal_->value() > 0.0) {
        fNumberLabel_->setText(QStringLiteral("f/%1").arg(focal_->value() / aperture, 0, 'f', 2));
    } else {
        fNumberLabel_->setText(QStringLiteral("N/A"));
    }
}

void MainWindow::rebuildMaterialList(const QString &selectName) {
    material_->blockSignals(true);
    material_->clear();
    int selectIdx = 0;
    for (int i = 0; i < materials_.size(); ++i) {
        material_->addItem(materials_[i].displayLabel(), i);
        if (!selectName.isEmpty() && materials_[i].name.compare(selectName, Qt::CaseInsensitive) == 0) {
            selectIdx = i;
        }
    }
    material_->addItem(QStringLiteral("Custom (manual n)"), -1);
    material_->setCurrentIndex(selectIdx);
    material_->blockSignals(false);
    applySelectedMaterial();
}

void MainWindow::applySelectedMaterial() {
    const int idx = material_->currentData().toInt();
    if (idx < 0 || idx >= materials_.size()) {
        materialInfo_->setText(QStringLiteral("Manual refractive index override (custom n)."));
        materialInfo_->setStyleSheet(QStringLiteral("color:#4e635a; font-weight:400; font-size:11px;"));
        return;
    }
    const OpticalMaterial &m = materials_[idx];
    const double wlNm = wavelength_->value();
    double n = m.nd;
    const bool ok = m.refractiveIndexAt(wlNm, &n);
    if (ok) {
        ior_->blockSignals(true);
        ior_->setValue(n);
        ior_->blockSignals(false);
    }
    QString info;
    if (m.vd > 0.0) {
        info += QStringLiteral("V_d = %1").arg(m.vd, 0, 'f', 1);
    }
    if (m.minWavelengthUm > 0.0 && m.maxWavelengthUm > 0.0) {
        if (!info.isEmpty()) info += QStringLiteral(" | ");
        info += QStringLiteral("Range: %1-%2 nm")
                    .arg(m.minWavelengthUm * 1000.0, 0, 'f', 0)
                    .arg(m.maxWavelengthUm * 1000.0, 0, 'f', 0);
    }
    const bool inRange = m.isWavelengthInRange(wlNm);
    if (!inRange) {
        info += QStringLiteral(" | Warning: wavelength outside material transmission band");
        materialInfo_->setStyleSheet(QStringLiteral("color:#9a4412; font-weight:500; font-size:11px;"));
    } else if (!ok) {
        info += QStringLiteral(" | Warning: invalid dispersion at this wavelength");
        materialInfo_->setStyleSheet(QStringLiteral("color:#9a4412; font-weight:500; font-size:11px;"));
    } else {
        materialInfo_->setStyleSheet(QStringLiteral("color:#4e635a; font-weight:400; font-size:11px;"));
    }
    materialInfo_->setText(info);
}

void MainWindow::importZemaxCatalog() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Import Zemax Glass Catalog (.AGF)"),
        QDir::homePath(), QStringLiteral("Zemax AGF (*.agf *.AGF);;All files (*)"),
        nullptr, QFileDialog::DontUseNativeDialog);
    if (path.isEmpty()) return;
    QVector<OpticalMaterial> imported;
    QString error;
    if (!loadZemaxAgfCatalog(path, &imported, &error)) {
        QMessageBox::warning(this, QStringLiteral("AGF import error"), error);
        return;
    }
    int added = 0;
    for (const auto &m : imported) {
        bool exists = false;
        for (auto &existing : materials_) {
            if (existing.name.compare(m.name, Qt::CaseInsensitive) == 0 &&
                existing.catalog.compare(m.catalog, Qt::CaseInsensitive) == 0) {
                existing = m;
                exists = true;
                break;
            }
        }
        if (!exists) {
            materials_.push_back(m);
            ++added;
        }
    }
    rebuildMaterialList(imported.first().name);
    status_->setText(QStringLiteral("Imported %1 glasses from %2 (%3 new).").arg(imported.size()).arg(QFileInfo(path).fileName()).arg(added));
}

void MainWindow::addCustomMaterial() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Add Custom Optical Material"));
    auto *layout = new QFormLayout(&dialog);
    auto *nameEdit = new QLineEdit;
    nameEdit->setPlaceholderText(QStringLiteral("e.g. MY_RESIN"));
    auto *catalogEdit = new QLineEdit(QStringLiteral("CUSTOM"));
    auto *ndSpin = new QDoubleSpinBox;
    ndSpin->setRange(1.01, 5.0);
    ndSpin->setDecimals(5);
    ndSpin->setValue(1.52);
    auto *vdSpin = new QDoubleSpinBox;
    vdSpin->setRange(5.0, 150.0);
    vdSpin->setDecimals(2);
    vdSpin->setValue(50.0);
    layout->addRow(QStringLiteral("Material name"), nameEdit);
    layout->addRow(QStringLiteral("Catalog"), catalogEdit);
    layout->addRow(QStringLiteral("Refractive index n_d (587.6 nm)"), ndSpin);
    layout->addRow(QStringLiteral("Abbe number V_d"), vdSpin);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;
    const QString name = nameEdit->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Invalid material"), QStringLiteral("Material name cannot be empty."));
        return;
    }
    OpticalMaterial m;
    m.name = name;
    m.catalog = catalogEdit->text().trimmed().isEmpty() ? QStringLiteral("CUSTOM") : catalogEdit->text().trimmed().toUpper();
    m.dispersionFormula = 0;
    m.nd = ndSpin->value();
    m.vd = vdSpin->value();
    customMaterials_.push_back(m);
    materials_.push_back(m);
    QDir().mkpath(QFileInfo(customMaterialsPath_).absolutePath());
    QString err;
    if (!saveCustomMaterials(customMaterialsPath_, customMaterials_, &err)) {
        status_->setText(err);
    }
    rebuildMaterialList(m.name);
}

void MainWindow::startDesign() {
    if (process_->state() != QProcess::NotRunning) return;
    status_->clear();
    outputPath_.clear();
    stlPath_.clear();
    datPath_.clear();
    save_->setEnabled(false);
    saveStl_->setEnabled(false);
    saveDat_->setEnabled(false);
    resultPath_->clear();
    if (target_->text().trimmed().isEmpty()) {
        status_->setText(QStringLiteral("Choose a target image first."));
        return;
    }
    QFileInfo solver(solverPath_);
    if (!solver.isFile() || !solver.isExecutable()) {
        status_->setText(QStringLiteral("Solver executable not found. Place it beside the app or specify --solver."));
        return;
    }
    currentDir_ = QDir(runsRoot_).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!QDir().mkpath(currentDir_)) {
        status_->setText(QStringLiteral("Could not create the run directory."));
        return;
    }
    QString error;
    if (!prepareImage(target_->text().trimmed(), imageSize_->currentData().toInt(),
                      QDir(currentDir_).filePath("target.png"), &error)) {
        status_->setText(error);
        return;
    }
    QString sourceArg;
    if (!source_->text().trimmed().isEmpty()) {
        sourceArg = QStringLiteral("source.png");
        if (!prepareImage(source_->text().trimmed(), imageSize_->currentData().toInt(),
                          QDir(currentDir_).filePath(sourceArg), &error)) {
            status_->setText(QStringLiteral("Source image: ") + error);
            return;
        }
    }
    DesignSettings settings;
    settings.resolution = resolution_->value();
    settings.focalLength = focal_->value();
    settings.thickness = thickness_->value();
    settings.lensWidth = lensWidth_->value();
    settings.lensHeight = lensHeight_->value();
    settings.shape = shape_->currentData().toString();
    settings.refractiveIndex = ior_->value();
    settings.wavelengthNm = wavelength_->value();
    const int matIdx = material_->currentData().toInt();
    settings.materialName = (matIdx >= 0 && matIdx < materials_.size()) ? materials_[matIdx].name : QStringLiteral("CUSTOM");
    settings.sourceDistance = srcDist_->value();
    settings.targetWidth = trgWidth_->value();
    settings.targetHeight = trgHeight_->value();
    settings.targetOffsetX = trgOffX_->value();
    settings.targetOffsetY = trgOffY_->value();
    settings.outerIterations = outerIterations_->value();
    settings.centerXY = true;
    settings.iterations = iterations_->value();
    settings.contrastLimit = contrast_->value();
    settings.stlOutput = QStringLiteral("output.stl");
    settings.zemaxDatOutput = QStringLiteral("zemax_grid_sag.dat");
    log_->clear();
    run_->setEnabled(false);
    cancel_->setEnabled(true);
    cancelRequested_ = false;
    status_->setText(QStringLiteral("Calculating…"));
    resultPath_->setText(QStringLiteral("Run directory: ") + QDir::toNativeSeparators(currentDir_));
    process_->setWorkingDirectory(currentDir_);
    process_->start(solver.absoluteFilePath(), solverArguments(settings, QStringLiteral("target.png"), sourceArg, QStringLiteral("output.obj")));
}

void MainWindow::appendOutput() {
    const QByteArray chunk = process_->readAllStandardOutput();
    if (chunk.isEmpty()) return;
    QFile file(QDir(currentDir_).filePath("run.log"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Append)) file.write(chunk);
    QTextCursor cursor = log_->textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(QString::fromLocal8Bit(chunk));
    log_->setTextCursor(cursor);
    if (log_->toPlainText().size() > 60000) {
        log_->setPlainText(log_->toPlainText().right(50000));
        log_->moveCursor(QTextCursor::End);
    }
}

void MainWindow::finished(int code, QProcess::ExitStatus exitStatus) {
    appendOutput();
    run_->setEnabled(true);
    cancel_->setEnabled(false);
    const QString output = QDir(currentDir_).filePath(QStringLiteral("output.obj"));
    const QString stlOutput = QDir(currentDir_).filePath(QStringLiteral("output.stl"));
    const QString datOutput = QDir(currentDir_).filePath(QStringLiteral("zemax_grid_sag.dat"));
    if (cancelRequested_ && exitStatus == QProcess::CrashExit) {
        status_->setText(QStringLiteral("Calculation stopped."));
    } else if (code == 0 && exitStatus == QProcess::NormalExit && QFileInfo(output).size() > 0) {
        outputPath_ = output;
        stlPath_ = QFileInfo(stlOutput).size() > 0 ? stlOutput : QString();
        datPath_ = QFileInfo(datOutput).size() > 0 ? datOutput : QString();
        status_->setText(QStringLiteral("Model is ready"));
        resultPath_->setText(QStringLiteral("Output: ") + QDir::toNativeSeparators(output));
        save_->setEnabled(true);
        saveStl_->setEnabled(!stlPath_.isEmpty());
        saveDat_->setEnabled(!datPath_.isEmpty());
    } else {
        QString reason;
        const auto lines = log_->toPlainText().split('\n', Qt::SkipEmptyParts);
        for (auto it = lines.crbegin(); it != lines.crend(); ++it) {
            const QString line = it->trimmed();
            for (const QString &word : {QStringLiteral("failed"), QStringLiteral("error"),
                                        QStringLiteral("abort"), QStringLiteral("exception"),
                                        QStringLiteral("invalid"), QStringLiteral("cannot"),
                                        QStringLiteral("could not"), QStringLiteral("assertion")}) {
                if (line.contains(word, Qt::CaseInsensitive)) {
                    reason = line.left(240);
                    break;
                }
            }
            if (!reason.isEmpty()) break;
        }
        status_->setText(QStringLiteral("Calculation failed (exit code %1). %2").arg(code).arg(reason));
        resultPath_->setText(QStringLiteral("Error log: ") + QDir::toNativeSeparators(QDir(currentDir_).filePath("run.log")));
    }
    cancelRequested_ = false;
}

bool MainWindow::saveModel(const QString &destination) {
    return saveFile(outputPath_, destination, QStringLiteral("OBJ model saved."));
}

bool MainWindow::saveFile(const QString &sourcePath, const QString &destination, const QString &okMessage) {
    if (sourcePath.isEmpty() || !QFileInfo::exists(sourcePath) || destination.isEmpty()) return false;
    if (QFileInfo(sourcePath).absoluteFilePath() == QFileInfo(destination).absoluteFilePath()) return true;
    QFile source(sourcePath);
    QSaveFile destinationFile(destination);
    if (!source.open(QIODevice::ReadOnly) || !destinationFile.open(QIODevice::WriteOnly)) {
        status_->setText(QStringLiteral("Could not save the file. Check the path and file permissions."));
        return false;
    }
    while (!source.atEnd()) {
        const QByteArray chunk = source.read(65536);
        if (chunk.isEmpty() || destinationFile.write(chunk) != chunk.size()) {
            destinationFile.cancelWriting();
            status_->setText(QStringLiteral("Could not finish writing the file; the previous file was left unchanged."));
            return false;
        }
    }
    if (!destinationFile.commit()) {
        status_->setText(QStringLiteral("Could not save the file. Check the path and file permissions."));
        return false;
    }
    status_->setText(okMessage);
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (process_ && process_->state() != QProcess::NotRunning) {
        status_->setText(QStringLiteral("Keep this window open until the calculation finishes or stops."));
        event->ignore();
        return;
    }
    QMainWindow::closeEvent(event);
}
