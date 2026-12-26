#include "window.h"
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QImageIOHandler>
#include <QImageReader>
#include <QKeySequence>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTabBar>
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
class SectionToggleFilter : public QObject {
public:
    SectionToggleFilter(QLabel *header, QWidget *body, const QString &title, QObject *parent)
        : QObject(parent), header_(header), body_(body), title_(title) {}
protected:
    bool eventFilter(QObject *obj, QEvent *event) override {
        if (obj == header_ && event->type() == QEvent::MouseButtonRelease) {
            const bool collapsed = !body_->isHidden();
            body_->setVisible(!collapsed);
            header_->setText((collapsed ? QStringLiteral("\u25b8  ") : QStringLiteral("\u25be  ")) + title_);
            return true;
        }
        return QObject::eventFilter(obj, event);
    }
private:
    QLabel *header_;
    QWidget *body_;
    QString title_;
};

QPushButton *makeButton(const QString &text, const QString &name = {}, const QString &variant = {}) {
    auto *b = new QPushButton(text);
    if (!name.isEmpty()) b->setObjectName(name);
    if (!variant.isEmpty()) b->setProperty("variant", variant);
    b->setMinimumHeight(34);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QFrame *makePanel(const QString &name = {}) {
    auto *f = new QFrame;
    if (!name.isEmpty()) f->setObjectName(name);
    f->setProperty("role", QStringLiteral("panel"));
    return f;
}

QFrame *makeStatCard(const QString &title, QLabel **valueOut) {
    auto *card = new QFrame;
    card->setProperty("role", QStringLiteral("statCard"));
    auto *box = new QVBoxLayout(card);
    box->setContentsMargins(12, 8, 12, 8);
    box->setSpacing(2);
    auto *lbl = new QLabel(title.toUpper());
    lbl->setProperty("role", QStringLiteral("statLabel"));
    auto *val = new QLabel(QStringLiteral("-"));
    val->setProperty("role", QStringLiteral("statValue"));
    box->addWidget(lbl);
    box->addWidget(val);
    *valueOut = val;
    return card;
}
} // namespace

QWidget *MainWindow::addCollapsibleSection(QVBoxLayout *parentLayout, const QString &title,
                                           QWidget *body, bool startCollapsed) {
    auto *header = new QLabel((startCollapsed ? QStringLiteral("\u25b8  ") : QStringLiteral("\u25be  ")) + title);
    header->setProperty("role", QStringLiteral("section"));
    header->setCursor(Qt::PointingHandCursor);
    header->setToolTip(QStringLiteral("Click to expand or collapse this section."));
    body->setVisible(!startCollapsed);
    header->installEventFilter(new SectionToggleFilter(header, body, title, header));
    parentLayout->addWidget(header);
    parentLayout->addWidget(body);
    return header;
}

MainWindow::MainWindow(const QString &solverPath, const QString &runsRoot,
                       const QString &samplesRoot, QWidget *parent)
    : QMainWindow(parent), solverPath_(solverPath), runsRoot_(runsRoot) {
    customMaterialsPath_ = QDir(QFileInfo(runsRoot_).absolutePath()).filePath(QStringLiteral("custom_materials.json"));
    materials_ = builtinMaterials();
    customMaterials_ = loadCustomMaterials(customMaterialsPath_);
    for (const auto &m : customMaterials_) materials_.push_back(m);

    QSettings prefs(QStringLiteral("CausticDesktop"), QStringLiteral("CausticDesktop"));
    const QString savedTheme = prefs.value(QStringLiteral("theme"), QStringLiteral("light")).toString();
    themeMode_ = (savedTheme == QStringLiteral("dark")) ? ThemeMode::Dark : ThemeMode::Light;

    setWindowTitle(QStringLiteral("Caustic Lens Designer"));
    setWindowIcon(QIcon(QStringLiteral(":/assets/caustic.png")));
    setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
    setMinimumSize(860, 620);
    resize(1220, 800);
    setLayoutDirection(Qt::LeftToRight);

    // Menu bar (View -> Dark mode)
    auto *viewMenu = menuBar()->addMenu(QStringLiteral("View"));
    darkModeAction_ = viewMenu->addAction(QStringLiteral("Dark mode"));
    darkModeAction_->setCheckable(true);
    darkModeAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    darkModeAction_->setChecked(themeMode_ == ThemeMode::Dark);
    connect(darkModeAction_, &QAction::toggled, this, [this](bool on) {
        setThemeMode(on ? ThemeMode::Dark : ThemeMode::Light, true);
    });

    auto *body = new QWidget(this);
    body->setObjectName(QStringLiteral("centralwidget"));
    setCentralWidget(body);
    auto *root = new QVBoxLayout(body);
    root->setContentsMargins(12, 10, 12, 10);
    root->setSpacing(10);

    // Compact top header row
    auto *headerRow = new QHBoxLayout;
    headerRow->setSpacing(12);
    auto *logo = new QLabel;
    logo->setObjectName(QStringLiteral("brandLogo"));
    logo->setFixedSize(42, 42);
    logo->setPixmap(windowIcon().pixmap(QSize(42, 42), devicePixelRatioF()));
    headerRow->addWidget(logo);
    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(1);
    auto *heading = new QLabel(QStringLiteral("Caustic Lens Designer"));
    heading->setProperty("role", QStringLiteral("title"));
    auto *subtitle = new QLabel(QStringLiteral("Freeform optical surface generator with Zemax export"));
    subtitle->setProperty("role", QStringLiteral("hint"));
    titleBox->addWidget(heading);
    titleBox->addWidget(subtitle);
    headerRow->addLayout(titleBox, 1);

    themeToggleBtn_ = makeButton(themeMode_ == ThemeMode::Dark ? QStringLiteral("Light mode") : QStringLiteral("Dark mode"),
                                 QStringLiteral("themeToggleButton"));
    themeToggleBtn_->setToolTip(QStringLiteral("Toggle light / dark theme (Ctrl+Shift+T)"));
    connect(themeToggleBtn_, &QPushButton::clicked, this, [this] {
        setThemeMode(themeMode_ == ThemeMode::Dark ? ThemeMode::Light : ThemeMode::Dark, true);
    });
    headerRow->addWidget(themeToggleBtn_);
    root->addLayout(headerRow);

    // Main vertical splitter: [workspace + side panel] over [log console]
    verticalSplit_ = new QSplitter(Qt::Vertical, body);
    verticalSplit_->setHandleWidth(7);
    verticalSplit_->setChildrenCollapsible(false);
    verticalSplit_->setOpaqueResize(true);
    root->addWidget(verticalSplit_, 1);

    mainSplit_ = new QSplitter(Qt::Horizontal, verticalSplit_);
    mainSplit_->setHandleWidth(7);
    mainSplit_->setChildrenCollapsible(false);
    mainSplit_->setOpaqueResize(true);

    // ---------- LEFT: Workspace card (stat cards + preview + export actions) ----------
    auto *workspacePanel = makePanel(QStringLiteral("workspacePanel"));
    workspacePanel->setMinimumWidth(360);
    auto *wsLayout = new QVBoxLayout(workspacePanel);
    wsLayout->setContentsMargins(14, 14, 14, 14);
    wsLayout->setSpacing(12);

    auto *statsRow = new QHBoxLayout;
    statsRow->setSpacing(10);
    statsRow->addWidget(makeStatCard(QStringLiteral("Aperture"), &statAperture_), 1);
    statsRow->addWidget(makeStatCard(QStringLiteral("Optics"), &statOptics_), 1);
    statsRow->addWidget(makeStatCard(QStringLiteral("Material"), &statMaterial_), 1);
    wsLayout->addLayout(statsRow);

    previewMode_ = new QComboBox;
    previewMode_->setObjectName(QStringLiteral("previewMode"));
    previewMode_->addItems({QStringLiteral("Target"), QStringLiteral("Predicted detector (STL, not Zemax)"),
                            QStringLiteral("Absolute error (normalized flux)")});
    previewMode_->setEnabled(false);
    wsLayout->addWidget(previewMode_);
    connect(previewMode_, &QComboBox::currentIndexChanged, this, [this](int index) {
        const QString names[] = {"target.png", "detector.png", "detector_error.png"};
        if (index >= 0 && index < 3) updatePreview(QDir(currentDir_).filePath(names[index]));
    });
    preview_ = new QLabel(QStringLiteral("Choose a target image to preview it here"));
    preview_->setProperty("role", QStringLiteral("preview"));
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumHeight(200);
    preview_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    wsLayout->addWidget(preview_, 1);

    status_ = new QLabel(QStringLiteral("Choose a target image to begin."));
    status_->setObjectName(QStringLiteral("runStatus"));
    status_->setWordWrap(true);
    wsLayout->addWidget(status_);

    resultPath_ = new QLabel;
    resultPath_->setProperty("role", QStringLiteral("hint"));
    resultPath_->setWordWrap(true);
    resultPath_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    wsLayout->addWidget(resultPath_);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(8);
    save_ = makeButton(QStringLiteral("Save OBJ"));
    save_->setToolTip(QStringLiteral("Save centered solid OBJ (mm) for CAD / Zemax Non-Sequential mode."));
    save_->setEnabled(false);
    actions->addWidget(save_);
    connect(save_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save OBJ model"),
                                                          QDir::homePath() + "/caustic-lens.obj", QStringLiteral("OBJ (*.obj)"),
                                                          nullptr, QFileDialog::DontUseNativeDialog);
        if (!path.isEmpty() && !saveModel(path)) QMessageBox::warning(this, QStringLiteral("Save error"), status_->text());
    });

    saveStl_ = makeButton(QStringLiteral("Save STL (Zemax)"), QStringLiteral("saveStlButton"));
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

    saveDat_ = makeButton(QStringLiteral("Save Grid Sag (.DAT)"), QStringLiteral("saveDatButton"));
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

    exportZemax_ = makeButton(QStringLiteral("Export Zemax Project"), QStringLiteral("exportZemaxButton"), QStringLiteral("primary"));
    exportZemax_->setToolTip(QStringLiteral("Export Zemax inputs (STL, OBJ, Grid Sag .DAT, RunCaustic.cmd, ZPL launcher, ZOS-API Python script, config JSON, and instructions)."));
    exportZemax_->setEnabled(false);
    actions->addWidget(exportZemax_);
    connect(exportZemax_, &QPushButton::clicked, this, [this] { exportZemaxProject(); });

    actions->addStretch();
    cancel_ = makeButton(QStringLiteral("Stop calculation"), QStringLiteral("cancelButton"), QStringLiteral("danger"));
    cancel_->setEnabled(false);
#ifdef Q_OS_UNIX
    if (::kill(::getpid(), 0) != 0) {
        cancel_->hide();
        cancel_->setToolTip(QStringLiteral("This environment does not allow stopping the solver process."));
    }
#endif
    actions->addWidget(cancel_);
    wsLayout->addLayout(actions);

    connect(cancel_, &QPushButton::clicked, this, [this] {
        if (process_ && process_->state() != QProcess::NotRunning) {
            cancelRequested_ = true;
            cancel_->setEnabled(false);
            status_->setText(QStringLiteral("Stop request sent..."));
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

    // ---------- RIGHT: Collapsible Side Panel + pinned Build button ----------
    auto *sidePanel = makePanel(QStringLiteral("sidePanel"));
    sidePanel->setMinimumWidth(360);
    sidePanel->setMaximumWidth(640);
    auto *sideOuter = new QVBoxLayout(sidePanel);
    sideOuter->setContentsMargins(12, 10, 12, 12);
    sideOuter->setSpacing(10);

    // Separate top tabs for Refractive (Lens) and Reflective (Mirror) modes
    modeTabs_ = new QTabBar;
    modeTabs_->setObjectName(QStringLiteral("opticalModeTabs"));
    modeTabs_->setExpanding(true);
    modeTabs_->setDrawBase(false);
    modeTabs_->addTab(QStringLiteral("Refractive (Lens)"));
    modeTabs_->addTab(QStringLiteral("Reflective (Mirror)"));
    modeTabs_->setToolTip(QStringLiteral("Switch between refractive transmissive lens and reflective mirror caustic design."));
    sideOuter->addWidget(modeTabs_);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *scrollContent = new QWidget;
    auto *sections = new QVBoxLayout(scrollContent);
    sections->setContentsMargins(0, 0, 4, 0);
    sections->setSpacing(6);
    scroll->setWidget(scrollContent);
    sideOuter->addWidget(scroll, 1);

    // 1. Target pattern
    auto *targetBody = new QWidget;
    auto *targetLayout = new QVBoxLayout(targetBody);
    targetLayout->setContentsMargins(0, 4, 0, 6);
    targetLayout->setSpacing(6);
    auto *targetRow = new QHBoxLayout;
    target_ = new QLineEdit;
    target_->setObjectName(QStringLiteral("targetPath"));
    target_->setPlaceholderText(QStringLiteral("PNG, JPG, WebP or BMP image (auto-fits lens size)"));
    targetRow->addWidget(target_, 1);
    auto *browse = makeButton(QStringLiteral("Browse"));
    targetRow->addWidget(browse);
    targetLayout->addLayout(targetRow);
    connect(browse, &QPushButton::clicked, this, [this] { chooseImage(target_); });
    connect(target_, &QLineEdit::textChanged, this, [this](const QString &path) {
        previewMode_->setCurrentIndex(0);
        previewMode_->setEnabled(false);
        adaptLensSizeToImage(path);
        updatePreview(path);
    });
    auto *samples = new QHBoxLayout;
    auto *sampleLbl = new QLabel(QStringLiteral("Samples:"));
    sampleLbl->setProperty("role", QStringLiteral("hint"));
    samples->addWidget(sampleLbl);
    for (const auto &item : {qMakePair(QStringLiteral("Ring"), QStringLiteral("ring.png")),
                             qMakePair(QStringLiteral("Einstein"), QStringLiteral("einstein.png"))}) {
        auto *sample = makeButton(item.first);
        sample->setMinimumHeight(28);
        const QString path = QDir(samplesRoot).filePath(item.second);
        sample->setEnabled(QFileInfo::exists(path));
        connect(sample, &QPushButton::clicked, this, [this, path] { target_->setText(path); });
        samples->addWidget(sample);
    }
    samples->addStretch();
    targetLayout->addLayout(samples);
    addCollapsibleSection(sections, QStringLiteral("TARGET PATTERN"), targetBody, false);

    // 2. Source distribution
    auto *sourceBody = new QWidget;
    auto *sourceLayout = new QVBoxLayout(sourceBody);
    sourceLayout->setContentsMargins(0, 4, 0, 6);
    sourceLayout->setSpacing(6);
    auto *sourceRow = new QHBoxLayout;
    source_ = new QLineEdit;
    source_->setObjectName(QStringLiteral("sourcePath"));
    source_->setPlaceholderText(QStringLiteral("Empty = uniform illumination"));
    sourceRow->addWidget(source_, 1);
    auto *sourceBrowse = makeButton(QStringLiteral("Browse"));
    sourceRow->addWidget(sourceBrowse);
    auto *clearSource = makeButton(QStringLiteral("Clear"));
    sourceRow->addWidget(clearSource);
    sourceLayout->addLayout(sourceRow);
    connect(sourceBrowse, &QPushButton::clicked, this, [this] { chooseImage(source_); });
    connect(clearSource, &QPushButton::clicked, source_, &QLineEdit::clear);
    auto *sourceNote = new QLabel(QStringLiteral("Optional projected irradiance at the lens exit. A mask or finite source distance generates a weighted Source File."));
    sourceNote->setProperty("role", QStringLiteral("hint"));
    sourceNote->setWordWrap(true);
    sourceLayout->addWidget(sourceNote);
    addCollapsibleSection(sections, QStringLiteral("SOURCE DISTRIBUTION"), sourceBody, true);

    // 3. Lens geometry
    auto *geomBody = new QWidget;
    auto *geomForm = new QFormLayout(geomBody);
    geomForm->setContentsMargins(0, 4, 0, 6);
    geomForm->setSpacing(8);
    shape_ = new QComboBox;
    shape_->setObjectName(QStringLiteral("lensShape"));
    shape_->addItem(QStringLiteral("Rectangle"), QStringLiteral("rect"));
    shape_->addItem(QStringLiteral("Circle / Ellipse"), QStringLiteral("circle"));
    geomForm->addRow(QStringLiteral("Frame shape"), shape_);
    lensWidth_ = new QDoubleSpinBox;
    lensWidth_->setObjectName(QStringLiteral("lensWidth"));
    lensWidth_->setRange(0.1, 10000.0);
    lensWidth_->setDecimals(3);
    lensWidth_->setSingleStep(1.0);
    lensWidth_->setValue(50.0);
    lensWidth_->setSuffix(QStringLiteral(" mm"));
    geomForm->addRow(QStringLiteral("Width / diameter (mm)"), lensWidth_);
    lensHeight_ = new QDoubleSpinBox;
    lensHeight_->setObjectName(QStringLiteral("lensHeight"));
    lensHeight_->setRange(0.1, 10000.0);
    lensHeight_->setDecimals(3);
    lensHeight_->setSingleStep(1.0);
    lensHeight_->setValue(50.0);
    lensHeight_->setSuffix(QStringLiteral(" mm"));
    geomForm->addRow(QStringLiteral("Height (mm)"), lensHeight_);
    thickness_ = new QDoubleSpinBox;
    thickness_->setRange(0.05, 500.0);
    thickness_->setDecimals(3);
    thickness_->setSingleStep(0.5);
    thickness_->setValue(5.0);
    thickness_->setSuffix(QStringLiteral(" mm"));
    geomForm->addRow(QStringLiteral("Min thickness (mm)"), thickness_);
    resolution_ = new QSpinBox;
    resolution_->setObjectName(QStringLiteral("resolution"));
    resolution_->setRange(8, 512);
    resolution_->setValue(DesignSettings{}.resolution);
    resolution_->setToolTip(QStringLiteral("Try 2-3 mesh intervals per detector pixel. Check the predicted error after solving."));
    resolution_->setSuffix(QStringLiteral(" verts"));
    geomForm->addRow(QStringLiteral("Mesh resolution"), resolution_);
    addCollapsibleSection(sections, QStringLiteral("LENS GEOMETRY"), geomBody, false);

    // 4a. Shared optical distance & source
    auto *optBody = new QWidget;
    auto *optForm = new QFormLayout(optBody);
    optForm->setContentsMargins(0, 4, 0, 6);
    optForm->setSpacing(8);
    focal_ = new QDoubleSpinBox;
    focal_->setObjectName(QStringLiteral("focalLength"));
    focal_->setRange(0.2, 100000.0);
    focal_->setDecimals(3);
    focal_->setSingleStep(5.0);
    focal_->setValue(100.0);
    focal_->setSuffix(QStringLiteral(" mm"));
    optForm->addRow(QStringLiteral("Screen distance f (mm)"), focal_);
    fNumberLabel_ = new QLabel(QStringLiteral("f/2.00"));
    fNumberLabel_->setObjectName(QStringLiteral("fNumberLabel"));
    optForm->addRow(QStringLiteral("Effective f/#"), fNumberLabel_);
    srcDist_ = new QDoubleSpinBox;
    srcDist_->setObjectName(QStringLiteral("sourceDistance"));
    srcDist_->setRange(0.0, 100000.0);
    srcDist_->setDecimals(3);
    srcDist_->setSingleStep(10.0);
    srcDist_->setValue(0.0);
    srcDist_->setSuffix(QStringLiteral(" mm"));
    srcDist_->setSpecialValueText(QStringLiteral("Infinity (collimated)"));
    optForm->addRow(QStringLiteral("Apparent source distance (mm)"), srcDist_);
    addCollapsibleSection(sections, QStringLiteral("OPTICAL DISTANCE"), optBody, false);

    // 4b. Dedicated Refractive (Lens) section — visible only on Refractive tab
    refractiveSection_ = new QWidget;
    auto *refrWrap = new QVBoxLayout(refractiveSection_);
    refrWrap->setContentsMargins(0, 0, 0, 0);
    refrWrap->setSpacing(4);
    auto *refrBody = new QWidget;
    auto *refrForm = new QFormLayout(refrBody);
    refrForm->setContentsMargins(0, 4, 0, 6);
    refrForm->setSpacing(8);
    wavelength_ = new QDoubleSpinBox;
    wavelength_->setObjectName(QStringLiteral("wavelengthNm"));
    wavelength_->setRange(150.0, 20000.0);
    wavelength_->setDecimals(1);
    wavelength_->setSingleStep(10.0);
    wavelength_->setValue(587.6);
    wavelength_->setSuffix(QStringLiteral(" nm"));
    refrForm->addRow(QStringLiteral("Wavelength (nm)"), wavelength_);
    material_ = new QComboBox;
    material_->setObjectName(QStringLiteral("materialPreset"));
    material_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    material_->setMinimumContentsLength(14);
    refrForm->addRow(QStringLiteral("Material (Zemax)"), material_);
    auto *matButtons = new QHBoxLayout;
    matButtons->setSpacing(6);
    auto *importAgfBtn = makeButton(QStringLiteral("Import .AGF"), QStringLiteral("importAgfButton"));
    importAgfBtn->setMinimumHeight(28);
    importAgfBtn->setToolTip(QStringLiteral("Load any Zemax OpticStudio .AGF glass catalog."));
    auto *addCustomBtn = makeButton(QStringLiteral("Add custom"), QStringLiteral("addCustomMaterialButton"));
    addCustomBtn->setMinimumHeight(28);
    addCustomBtn->setToolTip(QStringLiteral("Define and save a custom material."));
    matButtons->addWidget(importAgfBtn);
    matButtons->addWidget(addCustomBtn);
    refrForm->addRow(QString(), matButtons);
    materialInfo_ = new QLabel;
    materialInfo_->setObjectName(QStringLiteral("materialInfo"));
    materialInfo_->setProperty("role", QStringLiteral("hint"));
    materialInfo_->setWordWrap(true);
    refrForm->addRow(QString(), materialInfo_);
    ior_ = new QDoubleSpinBox;
    ior_->setObjectName(QStringLiteral("refractiveIndex"));
    ior_->setRange(1.01, 5.0);
    ior_->setDecimals(5);
    ior_->setSingleStep(0.01);
    ior_->setValue(1.5400);
    refrForm->addRow(QStringLiteral("Refractive index n"), ior_);
    addCollapsibleSection(refrWrap, QStringLiteral("REFRACTIVE LENS MATERIAL"), refrBody, false);
    sections->addWidget(refractiveSection_);

    // 4c. Dedicated Reflective (Mirror) section — visible only on Reflective tab
    reflectiveSection_ = new QWidget;
    auto *reflWrap = new QVBoxLayout(reflectiveSection_);
    reflWrap->setContentsMargins(0, 0, 0, 0);
    reflWrap->setSpacing(4);
    auto *reflBody = new QWidget;
    auto *reflForm = new QFormLayout(reflBody);
    reflForm->setContentsMargins(0, 4, 0, 6);
    reflForm->setSpacing(8);
    reflectAngle_ = new QDoubleSpinBox;
    reflectAngle_->setObjectName(QStringLiteral("reflectAngle"));
    reflectAngle_->setRange(0.0, 75.0);
    reflectAngle_->setDecimals(1);
    reflectAngle_->setSingleStep(5.0);
    reflectAngle_->setValue(30.0);
    reflectAngle_->setSuffix(QStringLiteral(" deg"));
    reflectAngle_->setToolTip(QStringLiteral("Polar reflection angle from the mirror +Z normal (0 = on-axis, 30-45 deg avoids shadowing)."));
    reflForm->addRow(QStringLiteral("Reflection angle (deg)"), reflectAngle_);
    reflectAzimuth_ = new QDoubleSpinBox;
    reflectAzimuth_->setObjectName(QStringLiteral("reflectAzimuth"));
    reflectAzimuth_->setRange(0.0, 360.0);
    reflectAzimuth_->setDecimals(1);
    reflectAzimuth_->setSingleStep(15.0);
    reflectAzimuth_->setValue(0.0);
    reflectAzimuth_->setSuffix(QStringLiteral(" deg"));
    reflectAzimuth_->setToolTip(QStringLiteral("Direction around the Z axis for the reflected beam (0 = +X, 90 = +Y, 180 = -X, 270 = -Y)."));
    reflForm->addRow(QStringLiteral("Reflection azimuth (deg)"), reflectAzimuth_);
    auto *reflHint = new QLabel(QStringLiteral("Mirror mode has zero chromatic aberration. Recommended angle: 0-45 deg to avoid occlusion."));
    reflHint->setProperty("role", QStringLiteral("hint"));
    reflHint->setWordWrap(true);
    reflForm->addRow(QString(), reflHint);
    addCollapsibleSection(reflWrap, QStringLiteral("REFLECTIVE MIRROR ANGLES"), reflBody, false);
    sections->addWidget(reflectiveSection_);

    // 5. Target screen
    auto *trgBody = new QWidget;
    auto *trgForm = new QFormLayout(trgBody);
    trgForm->setContentsMargins(0, 4, 0, 6);
    trgForm->setSpacing(8);
    trgWidth_ = new QDoubleSpinBox;
    trgWidth_->setObjectName(QStringLiteral("targetWidth"));
    trgWidth_->setRange(0.1, 50000.0);
    trgWidth_->setDecimals(3);
    trgWidth_->setSingleStep(5.0);
    trgWidth_->setValue(50.0);
    trgWidth_->setSuffix(QStringLiteral(" mm"));
    trgForm->addRow(QStringLiteral("Target width (mm)"), trgWidth_);
    trgHeight_ = new QDoubleSpinBox;
    trgHeight_->setObjectName(QStringLiteral("targetHeight"));
    trgHeight_->setRange(0.1, 50000.0);
    trgHeight_->setDecimals(3);
    trgHeight_->setSingleStep(5.0);
    trgHeight_->setValue(50.0);
    trgHeight_->setSuffix(QStringLiteral(" mm"));
    trgForm->addRow(QStringLiteral("Target height (mm)"), trgHeight_);
    trgOffX_ = new QDoubleSpinBox;
    trgOffX_->setObjectName(QStringLiteral("targetOffsetX"));
    trgOffX_->setRange(-50000.0, 50000.0);
    trgOffX_->setDecimals(3);
    trgOffX_->setSingleStep(1.0);
    trgOffX_->setValue(0.0);
    trgOffX_->setSuffix(QStringLiteral(" mm"));
    trgForm->addRow(QStringLiteral("X offset (mm)"), trgOffX_);
    trgOffY_ = new QDoubleSpinBox;
    trgOffY_->setObjectName(QStringLiteral("targetOffsetY"));
    trgOffY_->setRange(-50000.0, 50000.0);
    trgOffY_->setDecimals(3);
    trgOffY_->setSingleStep(1.0);
    trgOffY_->setValue(0.0);
    trgOffY_->setSuffix(QStringLiteral(" mm"));
    trgForm->addRow(QStringLiteral("Y offset (mm)"), trgOffY_);
    addCollapsibleSection(sections, QStringLiteral("TARGET SCREEN"), trgBody, true);

    // 6. Solver settings
    auto *solBody = new QWidget;
    auto *solForm = new QFormLayout(solBody);
    solForm->setContentsMargins(0, 4, 0, 6);
    solForm->setSpacing(8);
    imageSize_ = new QComboBox;
    for (int size : {64, 128, 256, 512}) {
        imageSize_->addItem(QString::number(size) + QStringLiteral(" × ") + QString::number(size) + QStringLiteral(" px"), size);
    }
    imageSize_->setCurrentIndex(1);
    solForm->addRow(QStringLiteral("Image size (px)"), imageSize_);
    outerIterations_ = new QSpinBox;
    outerIterations_->setObjectName(QStringLiteral("outerIterations"));
    outerIterations_->setRange(1, 50);
    outerIterations_->setValue(10);
    outerIterations_->setSuffix(QStringLiteral(" iter"));
    solForm->addRow(QStringLiteral("Outer iterations"), outerIterations_);
    iterations_ = new QSpinBox;
    iterations_->setObjectName(QStringLiteral("iterations"));
    iterations_->setRange(10, 2000);
    iterations_->setValue(200);
    iterations_->setSuffix(QStringLiteral(" iter"));
    solForm->addRow(QStringLiteral("Max OT iterations"), iterations_);
    contrast_ = new QDoubleSpinBox;
    contrast_->setRange(2, 10000);
    contrast_->setDecimals(1);
    contrast_->setValue(200);
    solForm->addRow(QStringLiteral("Brightness ratio"), contrast_);
    addCollapsibleSection(sections, QStringLiteral("SOLVER SETTINGS"), solBody, true);

    sections->addStretch();

    // Pinned primary action button (always visible!)
    run_ = makeButton(QStringLiteral("Build lens model"), QStringLiteral("runButton"), QStringLiteral("primary"));
    run_->setMinimumHeight(42);
    sideOuter->addWidget(run_);
    connect(run_, &QPushButton::clicked, this, &MainWindow::startDesign);

    mainSplit_->addWidget(workspacePanel);
    mainSplit_->addWidget(sidePanel);
    mainSplit_->setStretchFactor(0, 1);
    mainSplit_->setStretchFactor(1, 0);
    mainSplit_->setSizes({760, 440});

    // ---------- BOTTOM: Solver Log Console ----------
    auto *consolePanel = makePanel(QStringLiteral("consolePanel"));
    consolePanel->setMinimumHeight(90);
    auto *consoleLayout = new QVBoxLayout(consolePanel);
    consoleLayout->setContentsMargins(12, 8, 12, 10);
    consoleLayout->setSpacing(6);
    auto *consoleHeader = new QHBoxLayout;
    auto *logTitle = new QLabel(QStringLiteral("SOLVER LOG"));
    logTitle->setProperty("role", QStringLiteral("section"));
    consoleHeader->addWidget(logTitle, 1);
    auto *clearLog = makeButton(QStringLiteral("Clear"), QString(), QStringLiteral("link"));
    clearLog->setMinimumHeight(24);
    consoleHeader->addWidget(clearLog);
    consoleLayout->addLayout(consoleHeader);
    log_ = new QTextEdit;
    log_->setObjectName(QStringLiteral("solverLog"));
    log_->setReadOnly(true);
    log_->setLayoutDirection(Qt::LeftToRight);
    log_->setPlaceholderText(QStringLiteral("Solver log appears here."));
    consoleLayout->addWidget(log_, 1);
    connect(clearLog, &QPushButton::clicked, log_, &QTextEdit::clear);

    verticalSplit_->addWidget(mainSplit_);
    verticalSplit_->addWidget(consolePanel);
    verticalSplit_->setStretchFactor(0, 1);
    verticalSplit_->setStretchFactor(1, 0);
    verticalSplit_->setSizes({580, 150});

    // Status bar note
    statusBar()->showMessage(QStringLiteral("Prototype: verify optical quality and thickness with ray tracing (Zemax) before fabrication."));

    // Signals for live updates
    connect(shape_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { updateOpticalReadout(); });
    connect(modeTabs_, &QTabBar::currentChanged, this, [this] { updateOpticalReadout(); });
    connect(reflectAngle_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { updateOpticalReadout(); });
    connect(reflectAzimuth_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { updateOpticalReadout(); });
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
            materialInfo_->setStyleSheet(QString());
        }
        updateOpticalReadout();
    });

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

    setThemeMode(themeMode_, false);
    rebuildMaterialList(QStringLiteral("SLA_CLEAR"));
    updateOpticalReadout();
}

void MainWindow::setThemeMode(ThemeMode mode, bool persist) {
    themeMode_ = mode;
    if (auto *app = qobject_cast<QApplication *>(QCoreApplication::instance())) {
        applyTheme(app, mode);
    } else {
        applyTheme(this, mode);
    }
    if (darkModeAction_) {
        darkModeAction_->blockSignals(true);
        darkModeAction_->setChecked(mode == ThemeMode::Dark);
        darkModeAction_->blockSignals(false);
    }
    if (themeToggleBtn_) {
        themeToggleBtn_->setText(mode == ThemeMode::Dark ? QStringLiteral("Light mode") : QStringLiteral("Dark mode"));
    }
    if (persist) {
        QSettings prefs(QStringLiteral("CausticDesktop"), QStringLiteral("CausticDesktop"));
        prefs.setValue(QStringLiteral("theme"), mode == ThemeMode::Dark ? QStringLiteral("dark") : QStringLiteral("light"));
    }
}

void MainWindow::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    if (!previewPath_.isEmpty()) {
        updatePreview(previewPath_);
    }
}

void MainWindow::chooseImage(QLineEdit *field) {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Choose an image"),
                                                     QDir::homePath(), QStringLiteral("Images (*.png *.jpg *.jpeg *.webp *.bmp)"),
                                                     nullptr, QFileDialog::DontUseNativeDialog);
    if (!path.isEmpty()) field->setText(path);
}

void MainWindow::adaptLensSizeToImage(const QString &path) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QSize sz = reader.size();
    if (!sz.isValid() || sz.width() <= 0 || sz.height() <= 0) {
        const QImage img = reader.read();
        if (img.isNull()) return;
        sz = img.size();
    } else if (reader.transformation() & QImageIOHandler::TransformationRotate90) {
        sz.transpose();
    }
    const double iw = static_cast<double>(sz.width());
    const double ih = static_cast<double>(sz.height());
    const double ref = qMax(lensWidth_->value(), lensHeight_->value());
    double newW = ref;
    double newH = ref;
    if (iw >= ih) {
        newH = qMax(0.1, ref * (ih / iw));
    } else {
        newW = qMax(0.1, ref * (iw / ih));
    }
    lensWidth_->blockSignals(true);
    lensHeight_->blockSignals(true);
    trgWidth_->blockSignals(true);
    trgHeight_->blockSignals(true);
    lensWidth_->setValue(newW);
    lensHeight_->setValue(newH);
    trgWidth_->setValue(newW);
    trgHeight_->setValue(newH);
    lensWidth_->blockSignals(false);
    lensHeight_->blockSignals(false);
    trgWidth_->blockSignals(false);
    trgHeight_->blockSignals(false);
    updateOpticalReadout();
    status_->setText(QStringLiteral("Image loaded (%1 x %2 px). Initial lens & target size set to %3 x %4 mm.")
                         .arg(sz.width()).arg(sz.height())
                         .arg(newW, 0, 'f', 1).arg(newH, 0, 'f', 1));
    status_->setStyleSheet(QString());
}

void MainWindow::updatePreview(const QString &path) {
    previewPath_ = path;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QImage image = reader.read();
    if (image.isNull()) {
        preview_->setPixmap(QPixmap());
        preview_->setText(QStringLiteral("Choose a target image to preview it here"));
        return;
    }
    const QSize targetSize = preview_->size().boundedTo(QSize(900, 900)).expandedTo(QSize(180, 180)) - QSize(16, 16);
    preview_->setText(QString());
    preview_->setPixmap(QPixmap::fromImage(image.scaled(targetSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}

void MainWindow::updateOpticalReadout() {
    const double w = lensWidth_->value();
    const double h = lensHeight_->value();
    const double f = focal_->value();
    const double aperture = qMin(w, h);
    const bool isCircle = (shape_->currentData().toString() == QStringLiteral("circle"));
    if (aperture > 0.0 && f > 0.0) {
        fNumberLabel_->setText(QStringLiteral("f/%1").arg(f / aperture, 0, 'f', 2));
        statOptics_->setText(QStringLiteral("f/%1  ·  f = %2 mm").arg(f / aperture, 0, 'f', 2).arg(f, 0, 'f', 1));
    } else {
        fNumberLabel_->setText(QStringLiteral("N/A"));
        statOptics_->setText(QStringLiteral("N/A"));
    }
    if (isCircle) {
        statAperture_->setText(qAbs(w - h) < 1e-4
            ? QStringLiteral("\u00d8 %1 mm  ·  Circle").arg(w, 0, 'f', 1)
            : QStringLiteral("%1 × %2 mm  ·  Ellipse").arg(w, 0, 'f', 1).arg(h, 0, 'f', 1));
    } else {
        statAperture_->setText(QStringLiteral("%1 × %2 mm  ·  Rect").arg(w, 0, 'f', 1).arg(h, 0, 'f', 1));
    }
    const bool isReflective = (modeTabs_->currentIndex() == 1);
    refractiveSection_->setVisible(!isReflective);
    reflectiveSection_->setVisible(isReflective);
    if (run_) {
        run_->setText(isReflective ? QStringLiteral("Build mirror model") : QStringLiteral("Build lens model"));
    }
    if (isReflective) {
        statMaterial_->setText(QStringLiteral("MIRROR  ·  %1 deg  ·  az %2")
                                   .arg(reflectAngle_->value(), 0, 'f', 1)
                                   .arg(reflectAzimuth_->value(), 0, 'f', 0));
    } else {
        const int matIdx = material_->currentData().toInt();
        const QString matName = (matIdx >= 0 && matIdx < materials_.size()) ? materials_[matIdx].name : QStringLiteral("CUSTOM");
        statMaterial_->setText(QStringLiteral("%1  ·  n = %2").arg(matName).arg(ior_->value(), 0, 'f', 4));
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
        materialInfo_->setStyleSheet(QString());
        updateOpticalReadout();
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
    if (m.vd > 0.0) info += QStringLiteral("V_d = %1").arg(m.vd, 0, 'f', 1);
    if (m.minWavelengthUm > 0.0 && m.maxWavelengthUm > 0.0) {
        if (!info.isEmpty()) info += QStringLiteral(" | ");
        info += QStringLiteral("Range: %1-%2 nm")
                    .arg(m.minWavelengthUm * 1000.0, 0, 'f', 0)
                    .arg(m.maxWavelengthUm * 1000.0, 0, 'f', 0);
    }
    if (!m.isWavelengthInRange(wlNm) || !ok) {
        info += QStringLiteral(" | Outside transmission band");
        materialInfo_->setStyleSheet(QStringLiteral("color:%1;").arg(statusColor(themeMode_, QStringLiteral("warning"))));
    } else {
        materialInfo_->setStyleSheet(QString());
    }
    materialInfo_->setText(info);
    updateOpticalReadout();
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
    ndSpin->setValue(1.54);
    auto *vdSpin = new QDoubleSpinBox;
    vdSpin->setRange(5.0, 150.0);
    vdSpin->setDecimals(2);
    vdSpin->setValue(45.0);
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
    previewMode_->setCurrentIndex(0);
    previewMode_->setEnabled(false);
    updatePreview(target_->text().trimmed());
    outputPath_.clear();
    stlPath_.clear();
    datPath_.clear();
    save_->setEnabled(false);
    saveStl_->setEnabled(false);
    saveDat_->setEnabled(false);
    exportZemax_->setEnabled(false);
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
    settings.opticalMode = (modeTabs_->currentIndex() == 1) ? QStringLiteral("reflective") : QStringLiteral("refractive");
    settings.reflectAngleDeg = reflectAngle_->value();
    settings.reflectAzimuthDeg = reflectAzimuth_->value();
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
    settings.detectorPrefix = QStringLiteral("detector");
    lastSettings_ = settings;
    lastAbbe_ = (matIdx >= 0 && matIdx < materials_.size()) ? materials_[matIdx].vd : 45.0;
    lastCatalog_ = (matIdx >= 0 && matIdx < materials_.size()) ? materials_[matIdx].catalog : QStringLiteral("CUSTOM");
    log_->clear();
    run_->setEnabled(false);
    cancel_->setEnabled(true);
    cancelRequested_ = false;
    status_->setText(QStringLiteral("Calculating..."));
    status_->setStyleSheet(QStringLiteral("color:%1;").arg(statusColor(themeMode_, QStringLiteral("info"))));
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
        status_->setStyleSheet(QStringLiteral("color:%1;").arg(statusColor(themeMode_, QStringLiteral("warning"))));
    } else if (code == 0 && exitStatus == QProcess::NormalExit && QFileInfo(output).size() > 0) {
        outputPath_ = output;
        stlPath_ = QFileInfo(stlOutput).size() > 0 ? stlOutput : QString();
        datPath_ = QFileInfo(datOutput).size() > 0 ? datOutput : QString();
        status_->setText(QStringLiteral("Model is ready"));
        status_->setStyleSheet(QStringLiteral("color:%1; font-weight:bold;").arg(statusColor(themeMode_, QStringLiteral("success"))));
        resultPath_->setText(QStringLiteral("Output: ") + QDir::toNativeSeparators(output));
        save_->setEnabled(true);
        saveStl_->setEnabled(!stlPath_.isEmpty());
        saveDat_->setEnabled(!datPath_.isEmpty());
        const bool predicted = QFileInfo(QDir(currentDir_).filePath("detector.json")).size() > 0;
        exportZemax_->setEnabled(!stlPath_.isEmpty() && !datPath_.isEmpty() && predicted);
        previewMode_->setEnabled(predicted);
        if (predicted) {
            previewMode_->setCurrentIndex(1);
            QFile json(QDir(currentDir_).filePath("detector.json"));
            if (json.open(QIODevice::ReadOnly)) {
                const auto stats = QJsonDocument::fromJson(json.readAll()).object();
                resultPath_->setText(QStringLiteral("STL prediction: TV error %1% | captured %2% | TIR %3%\n%4")
                    .arg(stats["totalVariation"].toDouble()*100,0,'f',2)
                    .arg(stats["captured"].toDouble()*100,0,'f',2)
                    .arg(stats["tir"].toDouble()*100,0,'f',2).arg(QDir::toNativeSeparators(output)));
            }
        }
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
        status_->setStyleSheet(QStringLiteral("color:%1; font-weight:bold;").arg(statusColor(themeMode_, QStringLiteral("error"))));
        resultPath_->setText(QStringLiteral("Error log: ") + QDir::toNativeSeparators(QDir(currentDir_).filePath("run.log")));
    }
    cancelRequested_ = false;
}

bool MainWindow::saveModel(const QString &destination) {
    return saveFile(outputPath_, destination, QStringLiteral("OBJ model saved."));
}

void MainWindow::exportZemaxProject() {
    if (outputPath_.isEmpty() || !QFileInfo::exists(outputPath_)) return;
    const QString folder = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Select Folder for Zemax Inputs (Empty Folder)"),
        QDir::homePath(), QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
    if (folder.isEmpty()) return;
    ZemaxExportOptions opts;
    opts.settings = lastSettings_;
    const bool isReflective = (lastSettings_.opticalMode == QStringLiteral("reflective"));
    opts.weightedSource = isReflective
        ? (lastSettings_.reflectAngleDeg > 0.0 || lastSettings_.sourceDistance > 0.0 || QFileInfo::exists(QDir(currentDir_).filePath("source.png")))
        : (lastSettings_.sourceDistance > 0.0 || QFileInfo::exists(QDir(currentDir_).filePath("source.png")));
    opts.abbeNumber = lastAbbe_;
    opts.materialCatalog = lastCatalog_;
    opts.objSourcePath = outputPath_;
    opts.stlSourcePath = stlPath_;
    opts.datSourcePath = datPath_;
    QString err;
    if (!exportZemaxProjectPackage(folder, opts, &err)) {
        status_->setText(err);
        status_->setStyleSheet(QStringLiteral("color:%1; font-weight:bold;").arg(statusColor(themeMode_, QStringLiteral("error"))));
        QMessageBox::warning(this, QStringLiteral("Zemax export error"), err);
        return;
    }
#ifdef Q_OS_WIN
    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("Run Zemax Automatically"),
        QStringLiteral("Zemax project exported.\n\nRun OpticStudio automatically now to build, ray-trace, and open the caustic report and .zmx project?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);
    if (answer == QMessageBox::Yes) {
        const QString launcher = QDir::toNativeSeparators(QDir(folder).filePath(QStringLiteral("RunCaustic.cmd")));
        const bool started = QProcess::startDetached(
            QStringLiteral("cmd.exe"),
            {QStringLiteral("/d"), QStringLiteral("/v:off"), QStringLiteral("/c"), launcher},
            folder);
        if (started) {
            status_->setText(QStringLiteral("Zemax automation started. The report and .zmx project will open automatically when finished."));
            status_->setStyleSheet(QStringLiteral("color:%1; font-weight:bold;").arg(statusColor(themeMode_, QStringLiteral("success"))));
            resultPath_->setText(QStringLiteral("Zemax project: ") + QDir::toNativeSeparators(folder));
            return;
        }
        status_->setText(QStringLiteral("Exported, but could not launch RunCaustic.cmd automatically. Double-click it in the export folder."));
        status_->setStyleSheet(QStringLiteral("color:%1; font-weight:bold;").arg(statusColor(themeMode_, QStringLiteral("warning"))));
        resultPath_->setText(QStringLiteral("Zemax project: ") + QDir::toNativeSeparators(folder));
        return;
    }
#endif
    status_->setText(QStringLiteral("Zemax project exported. Double-click RunCaustic.cmd on Windows to build, trace, and view results automatically."));
    status_->setStyleSheet(QStringLiteral("color:%1; font-weight:bold;").arg(statusColor(themeMode_, QStringLiteral("success"))));
    resultPath_->setText(QStringLiteral("Zemax project: ") + QDir::toNativeSeparators(folder));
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
