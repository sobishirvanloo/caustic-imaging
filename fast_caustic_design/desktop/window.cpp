#include "window.h"
#include <QCloseEvent>
#include <QComboBox>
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
    inputLayout->addWidget(group(QStringLiteral("3 · Geometry and solver settings"), &settingsLayout));
    auto *fields = new QFormLayout;
    fields->setSpacing(12);
    imageSize_ = new QComboBox;
    for (int size : {64, 128, 256, 512}) imageSize_->addItem(QString::number(size) + QStringLiteral(" × ") + QString::number(size), size);
    imageSize_->setCurrentIndex(1);
    fields->addRow(QStringLiteral("Computation image size"), imageSize_);
    resolution_ = new QSpinBox;
    resolution_->setObjectName("resolution");
    resolution_->setRange(8, 512);
    resolution_->setValue(64);
    fields->addRow(QStringLiteral("Lens mesh resolution"), resolution_);
    shape_ = new QComboBox;
    shape_->setObjectName("lensShape");
    shape_->addItem(QStringLiteral("Rectangle"), QStringLiteral("rect"));
    shape_->addItem(QStringLiteral("Circle / Ellipse"), QStringLiteral("circle"));
    fields->addRow(QStringLiteral("Lens frame shape"), shape_);
    lensWidth_ = new QDoubleSpinBox;
    lensWidth_->setObjectName("lensWidth");
    lensWidth_->setRange(0.05, 100.0);
    lensWidth_->setDecimals(3);
    lensWidth_->setSingleStep(0.1);
    lensWidth_->setValue(1.0);
    lensWidth_->setToolTip(QStringLiteral("Lens width (or diameter for a circle) in the same units as screen distance and thickness."));
    fields->addRow(QStringLiteral("Lens width"), lensWidth_);
    lensHeight_ = new QDoubleSpinBox;
    lensHeight_->setObjectName("lensHeight");
    lensHeight_->setRange(0.05, 100.0);
    lensHeight_->setDecimals(3);
    lensHeight_->setSingleStep(0.1);
    lensHeight_->setValue(1.0);
    lensHeight_->setToolTip(QStringLiteral("Lens height (equal to width for a circle; different for an ellipse)."));
    fields->addRow(QStringLiteral("Lens height"), lensHeight_);
    focal_ = new QDoubleSpinBox;
    focal_->setRange(0.2, 10);
    focal_->setSingleStep(0.1);
    focal_->setValue(1.5);
    fields->addRow(QStringLiteral("Screen distance"), focal_);
    thickness_ = new QDoubleSpinBox;
    thickness_->setRange(0.05, 5);
    thickness_->setSingleStep(0.05);
    thickness_->setValue(0.3);
    fields->addRow(QStringLiteral("Nominal lens thickness"), thickness_);
    iterations_ = new QSpinBox;
    iterations_->setObjectName("iterations");
    iterations_->setRange(10, 2000);
    iterations_->setValue(200);
    fields->addRow(QStringLiteral("Maximum solver iterations"), iterations_);
    contrast_ = new QDoubleSpinBox;
    contrast_->setRange(2, 10000);
    contrast_->setDecimals(1);
    contrast_->setValue(200);
    fields->addRow(QStringLiteral("Brightness ratio limit"), contrast_);
    settingsLayout->addLayout(fields);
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
    save_ = button(QStringLiteral("Save OBJ model"));
    save_->setEnabled(false);
    actions->addWidget(save_);
    connect(save_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save model"),
                                                          QDir::homePath() + "/caustic-lens.obj", QStringLiteral("OBJ (*.obj)"),
                                                          nullptr, QFileDialog::DontUseNativeDialog);
        if (!path.isEmpty() && !saveModel(path)) QMessageBox::warning(this, QStringLiteral("Save error"), status_->text());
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

void MainWindow::startDesign() {
    if (process_->state() != QProcess::NotRunning) return;
    status_->clear();
    outputPath_.clear();
    save_->setEnabled(false);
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
    settings.iterations = iterations_->value();
    settings.contrastLimit = contrast_->value();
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
    if (cancelRequested_ && exitStatus == QProcess::CrashExit) {
        status_->setText(QStringLiteral("Calculation stopped."));
    } else if (code == 0 && exitStatus == QProcess::NormalExit && QFileInfo(output).size() > 0) {
        outputPath_ = output;
        status_->setText(QStringLiteral("Model is ready"));
        resultPath_->setText(QStringLiteral("Output: ") + QDir::toNativeSeparators(output));
        save_->setEnabled(true);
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
    if (outputPath_.isEmpty() || !QFileInfo::exists(outputPath_) || destination.isEmpty()) return false;
    if (QFileInfo(outputPath_).absoluteFilePath() == QFileInfo(destination).absoluteFilePath()) return true;
    QFile source(outputPath_);
    QSaveFile destinationFile(destination);
    if (!source.open(QIODevice::ReadOnly) || !destinationFile.open(QIODevice::WriteOnly)) {
        status_->setText(QStringLiteral("Could not save the OBJ. Check the path and file permissions."));
        return false;
    }
    while (!source.atEnd()) {
        const QByteArray chunk = source.read(65536);
        if (chunk.isEmpty() || destinationFile.write(chunk) != chunk.size()) {
            destinationFile.cancelWriting();
            status_->setText(QStringLiteral("Could not finish writing the OBJ; the previous file was left unchanged."));
            return false;
        }
    }
    if (!destinationFile.commit()) {
        status_->setText(QStringLiteral("Could not save the OBJ. Check the path and file permissions."));
        return false;
    }
    status_->setText(QStringLiteral("OBJ model saved."));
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
