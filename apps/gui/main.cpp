#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#include <TlHelp32.h>

#include <QtWidgets/QApplication>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QMap>
#include <QtCore/QMimeData>
#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QProcess>
#include <QtCore/QString>
#include <QtCore/QTime>
#include <QtCore/QTimer>
#include <QtCore/QVector>
#include <QtCore/QDir>
#include <QtCore/QTextStream>
#include <QtGui/QDrag>
#include <QtCore/QElapsedTimer>
#include <QtGui/QIcon>
#include <QtGui/QMouseEvent>
#include <QtGui/QPixmap>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QDialog>
#include <QtWidgets/QSystemTrayIcon>
#include <QtWidgets/QMenu>
#include <QtWidgets/QFileDialog>

#include "../../modules/audio/AudioManager.h"
#include "../../modules/input/InputManager.h"
#include "../../modules/monitor/MonitorManager.h"
#include "../../modules/session/SessionManager.h"

using namespace Qt;
namespace ms_input = multiseat::modules::input;
namespace ms_monitor = multiseat::modules::monitor;
namespace ms_audio = multiseat::modules::audio;
namespace ms_session = multiseat::modules::session;

class GraphWidget : public QWidget {
    Q_OBJECT
public:
    GraphWidget(const QString& title, const QColor& color, QWidget* parent = nullptr) 
        : QWidget(parent), m_title(title), m_color(color) { setMinimumHeight(150); m_history.fill(0, 60); }
    void addValue(int val) { m_history.removeFirst(); m_history.append(val); update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor(10, 10, 10)); p.setPen(QColor(30, 30, 30));
        for(int i = 0; i < width(); i += 40) p.drawLine(i, 0, i, height());
        for(int i = 0; i < height(); i += 30) p.drawLine(0, i, width(), i);
        if (m_history.isEmpty()) return;
        QPainterPath path; float step = (float)width() / (m_history.size() - 1);
        for(int i = 0; i < m_history.size(); ++i) {
            float x = i * step; float y = height() - (m_history[i] * (height() - 25) / 100.0f) - 15;
            if (i == 0) path.moveTo(x, y); else path.lineTo(x, y);
        }
        QLinearGradient grad(0, 0, 0, height()); grad.setColorAt(0, m_color.lighter(120)); grad.setColorAt(1, QColor(0, 0, 0, 0));
        QPainterPath fP = path; fP.lineTo(width(), height()); fP.lineTo(0, height());
        p.fillPath(fP, grad); p.setPen(QPen(m_color, 2)); p.drawPath(path);
        p.setPen(Qt::white); p.setFont(QFont("Segoe UI", 9, QFont::Bold));
        p.drawText(rect().adjusted(15, 10, 0, 0), Qt::AlignTop | Qt::AlignLeft, m_title + ": " + QString::number(m_history.last()) + "%");
    }
private:
    QString m_title; QColor m_color; QVector<int> m_history;
};

class DeviceWidget : public QFrame {
    Q_OBJECT
public:
    DeviceWidget(const QString& name, const QString& type, HANDLE handle = nullptr, const QString& path = "", QWidget* parent = nullptr)
        : QFrame(parent), m_name(name), m_type(type), m_handle(handle), m_path(path), m_inWorkstation(false), m_blinkVal(50), m_blinkDir(10) {
        setFixedSize(95, 85); auto* l = new QVBoxLayout(this); l->setContentsMargins(5, 5, 5, 5); l->setSpacing(2);
        QString icon = (type=="Monitor")?"🖥️":(type=="Keyboard")?"⌨️":(type=="Mouse")?"🖱️":(type=="Audio")?"🔊":"🎙️";
        m_iconLabel = new QLabel(icon, this); m_iconLabel->setAlignment(Qt::AlignCenter); m_iconLabel->setStyleSheet("font-size: 24px; background: transparent;"); l->addWidget(m_iconLabel);
        m_nameLabel = new QLabel(name, this); m_nameLabel->setAlignment(Qt::AlignCenter); m_nameLabel->setStyleSheet("font-size: 8px; color: #aaa; background: transparent;"); m_nameLabel->setWordWrap(true); l->addWidget(m_nameLabel);
        m_btnRem = new QPushButton("✕", this); m_btnRem->setFixedSize(16, 16); m_btnRem->hide();
        connect(m_btnRem, &QPushButton::clicked, this, &DeviceWidget::requestRemoval);
        m_statusLabel = new QLabel(this); m_statusLabel->setFixedSize(6, 6); m_statusLabel->setAutoFillBackground(true); m_statusLabel->setStyleSheet("border-radius: 3px;"); m_statusLabel->hide();
        m_blinkTimer = new QTimer(this); connect(m_blinkTimer, &QTimer::timeout, [this](){ 
            if(m_inWorkstation) {
                m_blinkVal += m_blinkDir;
                if (m_blinkVal > 230) { m_blinkVal = 230; m_blinkDir = -10; }
                else if (m_blinkVal < 50) { m_blinkVal = 50; m_blinkDir = 10; }
                QPalette pal = m_statusLabel->palette();
                pal.setColor(QPalette::Window, QColor(0, m_blinkVal, m_blinkVal/2));
                m_statusLabel->setPalette(pal);
            }
        });
        resetStyle();
    }
    void setInWorkstation(bool inWS) {
        m_inWorkstation = inWS; auto* l = qobject_cast<QVBoxLayout*>(layout());
        if (inWS) {
            setFixedSize(280, 38); if(l) l->setDirection(QBoxLayout::LeftToRight);
            m_iconLabel->setFixedSize(25, 28);
            m_iconLabel->setStyleSheet("font-size: 16px; background: transparent;"); 
            m_nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            m_nameLabel->setStyleSheet("font-size: 10px; color: white; font-weight: bold; background: transparent; padding-left: 20px;");
            m_btnRem->setStyleSheet("QPushButton { background: transparent; color: #555; border: none; font-weight: bold; font-size: 14px; } QPushButton:hover { color: #ff1744; }");
            m_btnRem->move(36, 11); m_btnRem->show();
            m_statusLabel->move(26, 6); m_statusLabel->show(); m_blinkTimer->start(40);
            setStyleSheet("DeviceWidget { background: #1a1a1a; border: 1px solid #333; } DeviceWidget:hover { background: #222; }");
        } else {
            setFixedSize(95, 85); if(l) l->setDirection(QBoxLayout::TopToBottom);
            m_iconLabel->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX); m_iconLabel->setMinimumSize(0,0);
            m_iconLabel->setStyleSheet("font-size: 24px; background: transparent;"); 
            m_nameLabel->setAlignment(Qt::AlignCenter);
            m_nameLabel->setStyleSheet("font-size: 8px; color: #aaa; background: transparent; padding-left: 0px;");
            m_btnRem->hide(); m_statusLabel->hide(); m_blinkTimer->stop(); resetStyle();
        }
    }
    void highlight() { setStyleSheet("DeviceWidget { background: #1b5e20; border: 2px solid #4caf50; }"); QTimer::singleShot(250, this, [this]() { if(m_inWorkstation) setInWorkstation(true); else resetStyle(); }); }
    void resetStyle() { setStyleSheet("DeviceWidget { background: #181818; border: 1px solid #333; } DeviceWidget:hover { border: 1px solid #ff1744; background: #222; }"); }
    QString devicePath() const { return m_path; }
    QString type() const { return m_type; }
    HANDLE handle() const { return m_handle; }
signals:
    void requestRemoval();
protected:
    void mousePressEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton && !m_inWorkstation) { auto* m = new QMimeData; m->setText(m_path); auto* d = new QDrag(this); d->setMimeData(m); d->setPixmap(grab()); d->setHotSpot(QPoint(47, 42)); d->exec(Qt::MoveAction); } }
private:
    QString m_name, m_type, m_path; HANDLE m_handle; QLabel *m_iconLabel, *m_nameLabel, *m_statusLabel; QPushButton *m_btnRem; bool m_inWorkstation; QTimer* m_blinkTimer; int m_blinkVal, m_blinkDir;
};

class WorkstationZone : public QGroupBox {
    Q_OBJECT
public:
    WorkstationZone(const QString& t, QWidget* p = nullptr) : QGroupBox(t, p) {
        setAcceptDrops(true); setMinimumSize(320, 400);
        setStyleSheet("WorkstationZone { border: 1px solid #333; margin-top: 30px; color: #ff1744; font-weight: bold; font-size: 15px; background: #111; } WorkstationZone::title { subcontrol-origin: margin; left: 15px; padding: 0 5px; }");
        m_l = new QVBoxLayout(this); m_l->setContentsMargins(15, 40, 15, 15); m_l->addStretch();
        m_ph = new QLabel("Drop Hardware Here", this); m_ph->setAlignment(Qt::AlignCenter); m_ph->setStyleSheet("color: #444; font-style: italic;"); m_l->addWidget(m_ph); m_l->addStretch();
    }
    void addDeviceWidget(DeviceWidget* w) { m_ph->hide(); w->setInWorkstation(true); m_l->insertWidget(0, w); w->show(); connect(w, &DeviceWidget::requestRemoval, [this, w]() { m_l->removeWidget(w); if (m_l->count() <= 2) m_ph->show(); emit deviceReleased(w); }); }
    void clearAll() { QList<DeviceWidget*> ws; for (int i=0; i<m_l->count(); ++i) { auto* w = qobject_cast<DeviceWidget*>(m_l->itemAt(i)->widget()); if(w) ws.append(w); } for (auto* w : ws) { m_l->removeWidget(w); w->setInWorkstation(false); emit deviceReleased(w); } m_ph->show(); }
    QJsonArray devices() const { QJsonArray a; for (int i=0; i<m_l->count(); ++i) { auto* w = qobject_cast<DeviceWidget*>(m_l->itemAt(i)->widget()); if(w) { QJsonObject o; o["path"] = w->devicePath(); a.append(o); } } return a; }
signals:
    void deviceDropped(const QString& p, WorkstationZone* z);
    void deviceReleased(DeviceWidget* w);
protected:
    void dragEnterEvent(QDragEnterEvent *e) override { e->acceptProposedAction(); setStyleSheet(styleSheet().replace("#333", "#ff1744")); }
    void dragLeaveEvent(QDragLeaveEvent*) override { setStyleSheet(styleSheet().replace("#ff1744", "#333")); }
    void dropEvent(QDropEvent *e) override { emit deviceDropped(e->mimeData()->text(), this); setStyleSheet(styleSheet().replace("#ff1744", "#333")); e->accept(); }
private:
    QVBoxLayout* m_l; QLabel* m_ph;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(QWidget *p = nullptr) : QMainWindow(p) {
        setWindowTitle("RyzeR MultiSeat"); setMinimumSize(1280, 850);
        QIcon appIcon(QApplication::applicationDirPath() + "/logo-rhansoft.png"); setWindowIcon(appIcon);
        setStyleSheet("background-color: #080808; color: #eee; font-family: 'Segoe UI';");
        setupTray(appIcon);
        auto* c = new QWidget(this); auto* mV = new QVBoxLayout(c); mV->setContentsMargins(0,0,0,0); mV->setSpacing(0);
        auto* header = new QFrame(this); header->setFixedHeight(70); header->setStyleSheet("background: #111; border-bottom: 1px solid #222;");
        auto* hL = new QHBoxLayout(header); hL->setContentsMargins(25, 0, 25, 0);
        auto* logoImg = new QLabel(this); if(!appIcon.isNull()) { logoImg->setPixmap(appIcon.pixmap(40, 40)); hL->addWidget(logoImg); hL->addSpacing(10); }
        auto* logo = new QLabel("RYZER PRO", this); logo->setStyleSheet("font-size: 20px; font-weight: 900; color: white;");
        auto* b = new QLabel("LICENSED", this); b->setStyleSheet("background: #1b5e20; color: white; padding: 2px 8px; font-size: 10px; font-weight: bold;");
        hL->addWidget(logo); hL->addWidget(b); hL->addStretch();
        auto* helpB = new QPushButton("HELP & DOCS", this); helpB->setStyleSheet("background: transparent; color: #555; border: 1px solid #333; padding: 5px 15px; font-size: 10px; font-weight: bold;");
        connect(helpB, &QPushButton::clicked, this, &MainWindow::showHelp); hL->addWidget(helpB);
        auto* sub = new QLabel("DISPATCHER SYSTEM", this); sub->setStyleSheet("color: #444; font-weight: bold; font-size: 11px; margin-left: 15px;");
        hL->addWidget(sub); mV->addWidget(header);
        m_t = new QTabWidget(this); m_t->setStyleSheet("QTabWidget::pane { border: none; } QTabBar::tab { background: #111; color: #666; padding: 12px 30px; font-weight: bold; } QTabBar::tab:selected { background: #ff1744; color: white; }");
        mV->addWidget(m_t);
        auto* lF = new QFrame(this); lF->setFixedHeight(80); lF->setStyleSheet("background: black; border-top: 1px solid #1a1a1a;");
        auto* lL = new QVBoxLayout(lF); lL->setContentsMargins(15, 5, 15, 5);
        m_con = new QTextEdit(this); m_con->setReadOnly(true); m_con->setStyleSheet("background: transparent; color: #ff1744; border: none; font-family: 'Consolas'; font-size: 10px;");
        lL->addWidget(m_con); mV->addWidget(lF);
        setupDash(); setupVis(); setupAppLauncher(); setupLogTab(); setupLic(); setCentralWidget(c); load(); 
        ms_input::InputManager::registerDevices((HWND)winId());
        
        // Asynchronous initialization to prevent blank screen
        QTimer::singleShot(100, this, [this](){
            detect();
            refreshInv();
            m_con->append("[SYSTEM] Interface ready. Hardware initialized.");
        });

        auto* tm = new QTimer(this); connect(tm, &QTimer::timeout, this, &MainWindow::updateStats); tm->start(1000);
        auto* logT = new QTimer(this); connect(logT, &QTimer::timeout, this, &MainWindow::syncLogs); logT->start(2000);
        checkService();
    }
protected:
    void closeEvent(QCloseEvent *event) override { if (m_trayIcon && m_trayIcon->isVisible()) { hide(); event->ignore(); } }
private:
    QTabWidget* m_t; QGridLayout* m_inv; QHBoxLayout* m_wsL; QTextEdit* m_con, *m_logView; GraphWidget *m_cpu, *m_ram; QLabel *m_spec, *m_cap;
    QMap<QString, DeviceWidget*> m_devs; QMap<HANDLE, DeviceWidget*> m_hMap; QList<WorkstationZone*> m_zs;
    QSystemTrayIcon* m_trayIcon = nullptr;
    qint64 m_logPos = 0;
    void checkService() {
        bool running = false;
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W pe32;
            pe32.dwSize = sizeof(PROCESSENTRY32W);
            if (Process32FirstW(hSnapshot, &pe32)) {
                do {
                    if (QString::fromWCharArray(pe32.szExeFile).compare("multiseat_service.exe", Qt::CaseInsensitive) == 0) {
                        running = true; break;
                    }
                } while (Process32NextW(hSnapshot, &pe32));
            }
            CloseHandle(hSnapshot);
        }
        if (!running) {
            int ret = QMessageBox::warning(this, "Service Belum Berjalan", "Service utama (multiseat_service.exe) belum berjalan!\n\nAplikasi tidak akan berfungsi normal tanpa service ini.\nApakah Anda ingin menjalankannya sekarang?", QMessageBox::Yes | QMessageBox::No);
            if (ret == QMessageBox::Yes) {
                QString p = QApplication::applicationDirPath() + "/multiseat_service.exe";
                if (QFile::exists(p)) { QProcess::startDetached(p, QStringList() << "--console"); m_con->append("[SYSTEM] Service started by GUI."); }
                else QMessageBox::critical(this, "Error", "multiseat_service.exe tidak ditemukan di:\n" + QApplication::applicationDirPath());
            }
        }
    }
    void setupTray(const QIcon& icon) {
        if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
        m_trayIcon = new QSystemTrayIcon(this); m_trayIcon->setIcon(icon);
        auto* menu = new QMenu(this);
        auto* open = menu->addAction("Open Dashboard"); connect(open, &QAction::triggered, this, &MainWindow::showNormal);
        menu->addSeparator();
        auto* quit = menu->addAction("Exit Fully"); connect(quit, &QAction::triggered, qApp, &QCoreApplication::quit);
        m_trayIcon->setContextMenu(menu);
        connect(m_trayIcon, &QSystemTrayIcon::activated, [this](QSystemTrayIcon::ActivationReason reason){ if(reason == QSystemTrayIcon::DoubleClick || reason == QSystemTrayIcon::Trigger) { showNormal(); activateWindow(); } });
        m_trayIcon->show();
    }
    void setupLogTab() {
        auto* w = new QWidget(); auto* v = new QVBoxLayout(w); v->setContentsMargins(20,20,20,20);
        auto* h = new QLabel("SYSTEM ACTIVITY LOGS", w); h->setStyleSheet("font-weight: bold; color: #ff1744; margin-bottom: 10px;"); v->addWidget(h);
        m_logView = new QTextEdit(w); m_logView->setReadOnly(true); m_logView->setStyleSheet("background: #0a0a0a; border: 1px solid #222; color: #00ff00; font-family: 'Consolas'; font-size: 11px;");
        v->addWidget(m_logView); m_t->addTab(w, "Logs");
    }
    void setupLic() { 
        auto* w = new QWidget(); auto* v = new QVBoxLayout(w); v->setContentsMargins(120, 60, 120, 60); 
        auto* card = new QFrame(w); card->setStyleSheet("background: #111; border: 1px solid #222; padding: 40px;"); 
        auto* cL = new QVBoxLayout(card); cL->addWidget(new QLabel("LICENSEE: Sekolah LABS-IT-AL-HAWARI")); 
        auto* st = new QLabel("✓ ACTIVATED"); st->setStyleSheet("color: #4caf50; font-weight: 900; font-size: 20px;"); 
        cL->addWidget(st); v->addWidget(card); v->addStretch(); m_t->addTab(w, "License"); 
    }
    void syncLogs() {
        QFile f(QApplication::applicationDirPath() + "/logs/multiseat.log");
        if (f.open(QIODevice::ReadOnly)) {
            qint64 size = f.size();
            if (size < m_logPos) m_logPos = 0; // File was truncated

            // Optimization: If reading from start and file is large, skip to the end
            if (m_logPos == 0 && size > 50000) {
                m_logPos = size - 50000;
            }

            f.seek(m_logPos);
            if (!f.atEnd()) {
                QTextStream in(&f); QString newContent = in.readAll();
                m_logPos = f.pos();
                m_logView->append(newContent);
                // Limit log view to last 1000 lines
                if (m_logView->document()->blockCount() > 1000) {
                    QTextCursor cursor = m_logView->textCursor();
                    cursor.movePosition(QTextCursor::Start);
                    cursor.movePosition(QTextCursor::Down, QTextCursor::KeepAnchor, 500);
                    cursor.removeSelectedText();
                }
                m_logView->verticalScrollBar()->setValue(m_logView->verticalScrollBar()->maximum());
            }
            f.close();
        }
    }
    void showHelp() {
        auto* d = new QDialog(this); d->setWindowTitle("Help"); d->setMinimumSize(600, 500); d->setStyleSheet("background: #111; color: #ccc;");
        auto* v = new QVBoxLayout(d); auto* t = new QTextEdit(d); t->setReadOnly(true); t->setStyleSheet("background: #080808; color: #bbb;");
        t->setHtml("<h3>RYZER PRO</h3><p>Mapping hardware via drag-and-drop. View system status in Logs tab.</p>");
        v->addWidget(t); auto* cl = new QPushButton("CLOSE", d); connect(cl, &QPushButton::clicked, d, &QDialog::accept); v->addWidget(cl); d->exec();
    }
    void setupDash() {
        auto* w = new QWidget(); auto* h = new QHBoxLayout(w); h->setContentsMargins(40,40,40,40); h->setSpacing(30);
        auto* l = new QVBoxLayout(); m_cpu = new GraphWidget("CPU LOAD", QColor(255, 23, 68), w); m_ram = new GraphWidget("RAM LOAD", QColor(0, 188, 212), w);
        l->addWidget(m_cpu); l->addSpacing(20); l->addWidget(m_ram); l->addStretch(); h->addLayout(l, 3);
        auto* r = new QVBoxLayout(); auto* box = new QFrame(w); box->setStyleSheet("background: #111; border: 1px solid #222;");
        auto* bL = new QVBoxLayout(box); bL->setContentsMargins(25, 25, 25, 25);
        m_spec = new QLabel("Scanning hardware...", box); m_spec->setStyleSheet("font-size: 13px; line-height: 160%;"); bL->addWidget(m_spec);
        m_cap = new QLabel("- SEATS", box); m_cap->setStyleSheet("color: #4caf50; font-size: 45px; font-weight: 900;"); bL->addWidget(m_cap); bL->addStretch(); r->addWidget(box); r->addStretch(); h->addLayout(r, 2);
        m_t->addTab(w, "Dashboard");
    }

    void setupAppLauncher() {
        auto* w = new QWidget(); auto* v = new QVBoxLayout(w); v->setContentsMargins(30, 30, 30, 30);
        auto* h = new QLabel("RYZER APP LAUNCHER (UNIVERSAL ISOLATION)", w); h->setStyleSheet("font-weight: bold; color: #ff1744; font-size: 16px; margin-bottom: 20px;"); v->addWidget(h);
        
        auto* sc = new QScrollArea(w); sc->setWidgetResizable(true); sc->setStyleSheet("background: transparent; border: none;");
        auto* scC = new QWidget(); auto* g = new QGridLayout(scC); g->setSpacing(20);
        
        for (int i = 0; i < 4; ++i) { // Support up to 4 Workstations in launcher for now
            auto* box = new QGroupBox(QString("Workstation %1").arg(i+1), scC);
            box->setStyleSheet("QGroupBox { border: 1px solid #333; margin-top: 20px; color: white; font-weight: bold; } QGroupBox::title { subcontrol-origin: margin; left: 10px; }");
            auto* bL = new QVBoxLayout(box);
            
            auto* btnChrome = new QPushButton("🚀 Launch Chrome", box);
            btnChrome->setStyleSheet("background: #333; color: white; padding: 10px; text-align: left;");
            connect(btnChrome, &QPushButton::clicked, [this, i](){ 
                launchApp(i+1, L"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe");
            });
            bL->addWidget(btnChrome);

            auto* btnVSCode = new QPushButton("💻 Launch VS Code", box);
            btnVSCode->setStyleSheet("background: #333; color: white; padding: 10px; text-align: left;");
            connect(btnVSCode, &QPushButton::clicked, [this, i](){ 
                launchApp(i+1, L"C:\\Users\\" + QString::fromLocal8Bit(qgetenv("USERNAME")).toStdWString() + L"\\AppData\\Local\\Programs\\Microsoft VS Code\\Code.exe");
            });
            bL->addWidget(btnVSCode);

            auto* btnOffice = new QPushButton("📄 Launch Word", box);
            btnOffice->setStyleSheet("background: #333; color: white; padding: 10px; text-align: left;");
            connect(btnOffice, &QPushButton::clicked, [this, i](){ 
                launchApp(i+1, L"C:\\Program Files\\Microsoft Office\\root\\Office16\\WINWORD.EXE");
            });
            bL->addWidget(btnOffice);

            auto* btnCustom = new QPushButton("📁 Launch Custom EXE...", box);
            btnCustom->setStyleSheet("background: #ff1744; color: white; font-weight: bold; padding: 10px;");
            connect(btnCustom, &QPushButton::clicked, [this, i](){ 
                QString file = QFileDialog::getOpenFileName(this, "Select Executable", "C:\\", "Executables (*.exe)");
                if (!file.isEmpty()) launchApp(i+1, file.toStdWString());
            });
            bL->addWidget(btnCustom);
            
            g->addWidget(box, i / 2, i % 2);
        }
        
        sc->setWidget(scC); v->addWidget(sc);
        m_t->addTab(w, "App Launcher");
    }

    void launchApp(int wsId, const std::wstring& path) {
        if (!QFile::exists(QString::fromStdWString(path))) {
            m_con->append(QString("[ERROR] App not found at: %1").arg(QString::fromStdWString(path)));
            return;
        }
        if (ms_session::SessionManager::getInstance().launchUniversalIsolatedApp(wsId, path)) {
            m_con->append(QString("[SYSTEM] WS %1: Launched %2 with Isolated Profile.").arg(wsId).arg(QString::fromStdWString(path).section('\\', -1)));
        } else {
            m_con->append(QString("[ERROR] Failed to launch isolated app for WS %1").arg(wsId));
        }
    }

    void detect() { SYSTEM_INFO si; GetSystemInfo(&si); MEMORYSTATUSEX m; m.dwLength = sizeof(m); GlobalMemoryStatusEx(&m); m_spec->setText(QString("<b>Hardware Profile</b><br>Threads: %1<br>Memory: %2 GB").arg(si.dwNumberOfProcessors).arg(m.ullTotalPhys / (1024*1024*1024))); m_cap->setText(QString("%1 SEATS").arg(si.dwNumberOfProcessors)); }
    void setupVis() {
        auto* w = new QWidget(); auto* h = new QHBoxLayout(w); h->setContentsMargins(20,20,20,20); h->setSpacing(20);
        auto* sBox = new QGroupBox("Inventory", w); sBox->setFixedWidth(240); sBox->setStyleSheet("QGroupBox { border: 1px solid #222; margin-top: 15px; padding-top: 10px; font-weight: bold; }");
        auto* sc = new QScrollArea(sBox); sc->setWidgetResizable(true); sc->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); sc->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); sc->setStyleSheet("background: transparent; border: none;");
        auto* c = new QWidget(); m_inv = new QGridLayout(c); m_inv->setSpacing(5); refreshInv(); sc->setWidget(c); auto* sL = new QVBoxLayout(sBox); sL->addWidget(sc); h->addWidget(sBox);
        auto* vC = new QVBoxLayout(); auto* wsH = new QHBoxLayout(); auto* wsT = new QLabel("Workstation Zones", w); wsT->setStyleSheet("font-weight: bold; font-size: 14px; color: #ff1744;"); auto* aW = new QPushButton("+ ADD WS", w); aW->setFixedSize(100, 30); aW->setStyleSheet("background: #2e7d32; color: white; font-weight: bold; border-radius: 2px;"); connect(aW, &QPushButton::clicked, this, &MainWindow::addWS); auto* autoB = new QPushButton("AUTO SETTING", w); autoB->setFixedSize(120, 30); autoB->setStyleSheet("background: #0288d1; color: white; font-weight: bold; border-radius: 2px;"); connect(autoB, &QPushButton::clicked, this, &MainWindow::autoSet); wsH->addWidget(wsT); wsH->addStretch(); wsH->addWidget(autoB); wsH->addSpacing(10); wsH->addWidget(aW); vC->addLayout(wsH);
        auto* wsSc = new QScrollArea(w); wsSc->setWidgetResizable(true); wsSc->setStyleSheet("background: transparent; border: none;"); auto* wsC = new QWidget(); m_wsL = new QHBoxLayout(wsC); m_wsL->setSpacing(20); addWS(); addWS(); wsSc->setWidget(wsC); vC->addWidget(wsSc);
        auto* act = new QHBoxLayout(); auto* rB = new QPushButton("RESET", w); rB->setFixedSize(120, 50); rB->setStyleSheet("background: #111; color: #ff1744; font-weight: bold; border: 1px solid #333;"); connect(rB, &QPushButton::clicked, this, &MainWindow::onReset); act->addWidget(rB);
        auto* aB = new QPushButton("TERAPKAN PENGATURAN", w); aB->setFixedHeight(50); aB->setStyleSheet("background: #ff1744; color: white; font-weight: bold;"); connect(aB, &QPushButton::clicked, this, &MainWindow::onApp); act->addWidget(aB, 1); vC->addLayout(act); h->addLayout(vC, 1); m_t->addTab(w, "Mapping");
    }
    void autoSet() {
        QList<QString> mons, keys, mices, audios, mics;
        for(int i=0; i<m_inv->count(); ++i) {
            auto* w = qobject_cast<DeviceWidget*>(m_inv->itemAt(i)->widget());
            if (w) {
                if (w->type() == "Monitor") mons.append(w->devicePath());
                else if (w->type() == "Keyboard") keys.append(w->devicePath());
                else if (w->type() == "Mouse") mices.append(w->devicePath());
                else if (w->type() == "Audio") audios.append(w->devicePath());
                else if (w->type() == "Mic") mics.append(w->devicePath());
            }
        }
        for(auto* z : m_zs) {
            bool hMon=false, hKey=false, hMouse=false, hAudio=false, hMic=false;
            QJsonArray devs = z->devices();
            for(auto v : devs) {
                QString dp = v.toObject()["path"].toString();
                if(m_devs.contains(dp)) {
                    QString t = m_devs[dp]->type();
                    if(t == "Monitor") hMon=true; else if(t == "Keyboard") hKey=true; else if(t == "Mouse") hMouse=true; else if(t == "Audio") hAudio=true; else if(t == "Mic") hMic=true;
                }
            }
            if (!hMon && !mons.isEmpty()) onDrop(mons.takeFirst(), z);
            if (!hKey && !keys.isEmpty()) onDrop(keys.takeFirst(), z);
            if (!hMouse && !mices.isEmpty()) onDrop(mices.takeFirst(), z);
            if (!hAudio && !audios.isEmpty()) onDrop(audios.takeFirst(), z);
            if (!hMic && !mics.isEmpty()) onDrop(mics.takeFirst(), z);
        }
    }
    void refreshInv() { 
        int monCount = 1;
        for(auto& m : ms_monitor::MonitorManager::enumerateMonitors()) {
            QString name = QString("MON #%1: %2").arg(monCount++).arg(QString::fromStdWString(m.monitorName).left(15));
            addDev(name, "Monitor", nullptr, QString::fromStdWString(m.deviceName)); 
        }
        for(auto& k : ms_input::InputManager::enumerateKeyboards()) {
            QString name = QString::fromStdWString(k.productName).trimmed();
            if(name.isEmpty()) name = "Generic Keyboard";
            addDev(name.left(20), "Keyboard", k.hDevice, QString::fromStdWString(k.devicePath)); 
        }
        for(auto& m : ms_input::InputManager::enumerateMice()) {
            QString name = QString::fromStdWString(m.productName).trimmed();
            if(name.isEmpty()) name = "Generic Mouse";
            addDev(name.left(20), "Mouse", m.hDevice, QString::fromStdWString(m.devicePath)); 
        }
        for(auto& a : ms_audio::AudioManager::enumerateRenderDevices()) addDev(QString::fromStdWString(a.friendlyName).left(20), "Audio", nullptr, QString::fromStdWString(a.id)); 
        for(auto& a : ms_audio::AudioManager::enumerateCaptureDevices()) addDev(QString::fromStdWString(a.friendlyName).left(20), "Mic", nullptr, QString::fromStdWString(a.id)); 
    }
    void updateStats() { static FILETIME pi, pk, pu; FILETIME i, k, u; if (GetSystemTimes(&i, &k, &u)) { auto f2i = [](FILETIME f){ return (((unsigned __int64)f.dwHighDateTime)<<32)|f.dwLowDateTime; }; unsigned __int64 di=f2i(i)-f2i(pi), dk=f2i(k)-f2i(pk), du=f2i(u)-f2i(pu); if(dk+du>0) m_cpu->addValue((int)(100-(di*100/(dk+du)))); pi=i; pk=k; pu=u; } MEMORYSTATUSEX m; m.dwLength=sizeof(m); if(GlobalMemoryStatusEx(&m)) m_ram->addValue((int)m.dwMemoryLoad); }
    void addDev(QString n, QString t, HANDLE h, QString p) { if(m_devs.contains(p)) return; auto* d = new DeviceWidget(n, t, h, p); m_devs[p]=d; if(h) m_hMap[h]=d; int c=m_inv->count(); m_inv->addWidget(d, c/2, c%2); }
    void addWS() { auto* z = new WorkstationZone(QString("WS %1").arg(m_zs.size()+1)); connect(z, &WorkstationZone::deviceDropped, this, &MainWindow::onDrop); connect(z, &WorkstationZone::deviceReleased, this, &MainWindow::onRel); m_wsL->addWidget(z); m_zs.append(z); }
    void onDrop(QString p, WorkstationZone* z) { if(m_devs.contains(p)){ auto* d=m_devs[p]; m_inv->removeWidget(d); z->addDeviceWidget(d); reL(); } }
    void onRel(DeviceWidget* d) { d->setInWorkstation(false); m_inv->addWidget(d); reL(); }
    void reL() { QList<DeviceWidget*> ws; for(int i=0; i<m_inv->count(); ++i){ auto* w=qobject_cast<DeviceWidget*>(m_inv->itemAt(i)->widget()); if(w) ws.append(w); } for(auto* w:ws) m_inv->removeWidget(w); for(int i=0; i<ws.size(); ++i) m_inv->addWidget(ws[i], i/2, i%2); }
    void onReset() { if(QMessageBox::question(this, "Reset", "Clear all?")==QMessageBox::Yes) for(auto* z:m_zs) z->clearAll(); }
    void onApp() { save(); rest(); QMessageBox::information(this, "Berhasil", "Pengaturan berhasil diterapkan dan Service dijalankan ulang!"); }
    void save() {
        QJsonObject r; QJsonArray zs; 
        for(int i = 0; i < m_zs.size(); ++i) { 
            auto* z = m_zs[i];
            QJsonObject o; o["title"]=z->title(); o["devices"]=z->devices(); zs.append(o); 
            
            // Phase 3: Update Audio Mapping
            QJsonArray devs = z->devices();
            for (auto v : devs) {
                QString dp = v.toObject()["path"].toString();
                if (m_devs.contains(dp) && m_devs[dp]->type() == "Audio") {
                    ms_audio::AudioManager::getInstance().assignDeviceToWorkstation(i + 1, dp.toStdWString());
                }
            }
        } 
        r["workstations"]=zs; 
        QFile f(QApplication::applicationDirPath()+"/config.json"); 
        if(f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(r).toJson()); 
        
        // Register for Auto-Start
        HKEY k; 
        if(RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &k)==ERROR_SUCCESS) { 
            // 1. Service (Engine)
            QString sP = QDir::toNativeSeparators(QApplication::applicationDirPath() + "/multiseat_service.exe"); 
            std::string p = sP.toStdString(); 
            RegSetValueExA(k, "RyzeR", 0, REG_SZ, (const BYTE*)p.c_str(), static_cast<DWORD>(p.length() + 1)); 

            // 2. GUI (Management - Start to Tray)
            QString gP = QDir::toNativeSeparators(QApplication::applicationDirPath() + "/multiseat_gui.exe") + " --tray";
            std::string gpStr = gP.toStdString();
            RegSetValueExA(k, "RyzeR_GUI", 0, REG_SZ, (const BYTE*)gpStr.c_str(), static_cast<DWORD>(gpStr.length() + 1));

            RegCloseKey(k); 
        } 
    }
    void load() { QFile f(QApplication::applicationDirPath()+"/config.json"); if(!f.exists()||!f.open(QIODevice::ReadOnly)) return; QJsonArray zs = QJsonDocument::fromJson(f.readAll()).object()["workstations"].toArray(); for(int i=0; i<zs.size(); ++i) { if(i>=m_zs.size()) addWS(); for(auto d : zs[i].toObject()["devices"].toArray()) onDrop(d.toObject()["path"].toString(), m_zs[i]); } }
    void rest() { QProcess::execute("taskkill /F /IM multiseat_service.exe"); QTimer::singleShot(850, this, [this](){ QString p=QApplication::applicationDirPath()+"/multiseat_service.exe"; if(QFile::exists(p)) QProcess::startDetached(p); m_con->append("[SYSTEM] Service Reloaded."); }); }
    bool nativeEvent(const QByteArray&, void* msg, qintptr*) override { 
        MSG* m = static_cast<MSG*>(msg); 
        if(m->message == WM_INPUT) { 
            RAWINPUT ri; UINT s = sizeof(ri); 
            if(GetRawInputData((HRAWINPUT)m->lParam, RID_INPUT, &ri, &s, sizeof(RAWINPUTHEADER)) != (UINT)-1) { 
                bool isClick = (ri.header.dwType == RIM_TYPEMOUSE && (ri.data.mouse.usButtonFlags & (RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN))); 
                bool isKey = (ri.header.dwType == RIM_TYPEKEYBOARD && (ri.data.keyboard.Flags & RI_KEY_BREAK) == 0); 
                if (isClick || isKey) { 
                    HANDLE h = ri.header.hDevice; 
                    if(m_hMap.contains(h)) m_hMap[h]->highlight(); 
                    // Throttle console logging to avoid UI lag
                    static QElapsedTimer lastLog;
                    if (!lastLog.isValid() || lastLog.elapsed() > 100) {
                        m_con->append(QString("[%1] Action on HW: 0x%2").arg(QTime::currentTime().toString("ss.zzz"), QString::number((quint64)h, 16))); 
                        if (m_con->document()->blockCount() > 50) { // Keep only 50 lines in mini-console
                            QTextCursor c = m_con->textCursor(); c.movePosition(QTextCursor::Start);
                            c.movePosition(QTextCursor::Down, QTextCursor::KeepAnchor, 1); c.removeSelectedText();
                        }
                        lastLog.restart();
                    }
                } 
            } 
        } 
        return false; 
    }
};
int main(int argc, char *argv[]) { 
    QApplication a(argc, argv); 
    
    bool startInTray = false;
    for (int i = 1; i < argc; ++i) {
        if (QString(argv[i]) == "--tray") startInTray = true;
    }

    HANDLE hMutex = CreateMutexA(NULL, FALSE, "RyzeRMultiSeatGUI_Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND hWnd = FindWindowA(NULL, "RyzeR MultiSeat");
        if (hWnd) {
            ShowWindow(hWnd, SW_RESTORE);
            SetForegroundWindow(hWnd);
        }
        CloseHandle(hMutex);
        return 0;
    }
    MainWindow w; 
    if (!startInTray) {
        w.show(); 
    }
    int ret = a.exec(); 
    CloseHandle(hMutex);
    return ret;
}
#include "main.moc"
