#pragma once
#include <QMainWindow>
#include <QProcess>
#include <QString>
#include "design.h"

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
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void startDesign();
    void appendOutput();
    void finished(int code, QProcess::ExitStatus status);
    void updatePreview(const QString &path);
    void chooseImage(QLineEdit *field);
    QString solverPath_;
    QString runsRoot_;
    QString currentDir_;
    QString outputPath_;
    bool cancelRequested_ = false;
    QProcess *process_ = nullptr;
    QLineEdit *target_ = nullptr;
    QLineEdit *source_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *resultPath_ = nullptr;
    QTextEdit *log_ = nullptr;
    QSpinBox *resolution_ = nullptr;
    QSpinBox *iterations_ = nullptr;
    QDoubleSpinBox *focal_ = nullptr;
    QDoubleSpinBox *thickness_ = nullptr;
    QDoubleSpinBox *lensWidth_ = nullptr;
    QDoubleSpinBox *lensHeight_ = nullptr;
    QComboBox *shape_ = nullptr;
    QDoubleSpinBox *contrast_ = nullptr;
    QComboBox *imageSize_ = nullptr;
    QPushButton *run_ = nullptr;
    QPushButton *cancel_ = nullptr;
    QPushButton *save_ = nullptr;
};
