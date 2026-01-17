#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QLineEdit>
#include <QDirIterator>
#include <QFileInfo>
#include <QDebug>
#include "tblmanager.h"
#include <QInputDialog>
// QUAN TRỌNG: Chỉ cần dùng 1 bộ giải mã này là đủ
#include "tpdecoder.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // 1. CẤU HÌNH GIAO DIỆN
    ui->splitter->setStretchFactor(0, 0);
    ui->splitter->setStretchFactor(1, 1);
    ui->splitter->setStretchFactor(2, 1);
    ui->splitter->setSizes(QList<int>() << 350 << 500 << 500);

      TblManager::loadTbl("my_zelda.tbl");

    ui->splitter_2->setStretchFactor(0, 1);
    ui->splitter_2->setStretchFactor(1, 0);
    ui->splitter_2->setSizes(QList<int>() << 900 << 200);

    // 2. SETUP MODEL
    m_model = new TranslationModel(this);
    ui->tblList->setModel(m_model);

    // Trang trí bảng
    ui->tblList->verticalHeader()->setDefaultSectionSize(30);
    ui->tblList->verticalHeader()->setVisible(false);
    ui->tblList->setAlternatingRowColors(true);
    ui->tblList->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    ui->tblList->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);

    // 3. KẾT NỐI SỰ KIỆN
    // KẾT NỐI SỰ KIỆN KHI CHỌN DÒNG TRÊN BẢNG
    connect(ui->tblList->selectionModel(), &QItemSelectionModel::currentChanged,
            [this](const QModelIndex &current, const QModelIndex &) {
                if (!current.isValid()) return;

                // Lấy dữ liệu của dòng đang chọn
                auto item = m_model->getEntry(current.row());

                // 1. Ô Text Gốc (Ở trên): Luôn hiện gốc
                ui->txtOriginal->setPlainText(item.original);

                // 2. Ô Dịch (Ở dưới): CHỖ BẠN CẦN ĐÂY
                // Nếu chưa có bản dịch (isEmpty) -> Hiện text gốc
                // Nếu đã có bản dịch -> Hiện text dịch
                if (item.translated.isEmpty()) {
                    ui->txtTranslation->setPlainText(item.original);
                } else {
                    ui->txtTranslation->setPlainText(item.translated);
                }

                // 3. Cập nhật cái khung Preview bên phải luôn cho đẹp
                ui->widget->setText(ui->txtTranslation->toPlainText());
            });

    connect(ui->txtTranslation, &QTextEdit::textChanged, [this]() {
        QString text = ui->txtTranslation->toPlainText();
        ui->widget->setText(text);
        QModelIndex idx = ui->tblList->currentIndex();
        if (idx.isValid()) {
            m_model->updateTranslation(idx.row(), text);
        }
    });

    // 4. KHỞI TẠO
    setProjectActionsEnabled(false);
    setWindowTitle("Tool Việt Hóa - Chưa mở Project");
}

MainWindow::~MainWindow()
{
    delete ui;
}

// =========================================================
// HELPER FUNCTIONS
// =========================================================
void MainWindow::setProjectActionsEnabled(bool enabled)
{
    ui->actionImport_Folder->setEnabled(enabled);
    ui->actionImport_Font->setEnabled(enabled);
    ui->actionSave->setEnabled(enabled);
    ui->actionSave_As->setEnabled(enabled);
    ui->actionClose->setEnabled(enabled);
    ui->txtTranslation->setEnabled(enabled);
    ui->tblList->setEnabled(enabled);
}

// =========================================================
// PROJECT ACTIONS
// =========================================================
void MainWindow::on_actionNew_Project_triggered()
{
    QString fileName = QFileDialog::getSaveFileName(this, "Tạo Project Mới", "", "Twilight Hylian Binary (*.thb)");
    if (fileName.isEmpty()) return;

    m_currentProjectPath = fileName;
    m_model->setEntries({});
    ui->txtOriginal->clear();
    ui->txtTranslation->clear();
    ui->widget->setText("");

    saveProject(m_currentProjectPath);
    setProjectActionsEnabled(true);
}

void MainWindow::on_actionOpen_Project_triggered()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Mở Project", "", "Twilight Hylian Binary (*.thb)");
    if (fileName.isEmpty()) return;

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) return;

    QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromBase64(file.readAll()));
    if (doc.isNull()) {
        QMessageBox::critical(this, "Lỗi", "File bị hỏng hoặc sai định dạng!");
        return;
    }

    m_model->fromJson(doc.object()["data"].toArray());
    m_currentProjectPath = fileName;
    setWindowTitle("Tool Việt Hóa - " + fileName);
    setProjectActionsEnabled(true);
}

void MainWindow::saveProject(const QString& path)
{
    QJsonObject root;
    root["version"] = "1.0";
    root["data"] = m_model->toJson();

    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(root).toJson().toBase64());
        file.close();
        setWindowTitle("Tool Việt Hóa - " + path);
    }
}

void MainWindow::on_actionSave_triggered()
{
    if (m_currentProjectPath.isEmpty()) on_actionSave_As_triggered();
    else {
        saveProject(m_currentProjectPath);
        QMessageBox::information(this, "Thông báo", "Lưu thành công!");
    }
}

void MainWindow::on_actionSave_As_triggered()
{
    QString fileName = QFileDialog::getSaveFileName(this, "Lưu Project", "", "Twilight Hylian Binary (*.thb)");
    if (!fileName.isEmpty()) {
        m_currentProjectPath = fileName;
        saveProject(fileName);
    }
}

void MainWindow::on_actionClose_triggered()
{
    m_model->setEntries({});
    ui->txtOriginal->clear();
    ui->txtTranslation->clear();
    ui->widget->setText("");
    m_currentProjectPath = "";
    setWindowTitle("Tool Việt Hóa - Chưa mở Project");
    setProjectActionsEnabled(false);
}

void MainWindow::on_actionExit_triggered()
{
    close();
}

// =========================================================
// IMPORT LOGIC (PHẦN QUAN TRỌNG ĐÃ SỬA)
// =========================================================

void MainWindow::on_actionImport_Folder_triggered()
{
    QString dirPath = QFileDialog::getExistingDirectory(this, "Chọn thư mục Game", "");
    if (dirPath.isEmpty()) return;

    QDirIterator it(dirPath, QStringList() << "*.bmg" << "*.arc", QDir::Files, QDirIterator::Subdirectories);

    int count = 0;
    while (it.hasNext()) {
        QString filePath = it.next();
        if (filePath.endsWith(".bmg", Qt::CaseInsensitive)) {
            parseBmgFile(filePath);
            count++;
        }
        else if (filePath.endsWith(".arc", Qt::CaseInsensitive)) {
            parseArcFile(filePath); // Hàm này đã được viết lại bên dưới
            count++;
        }
    }

    if (count > 0) QMessageBox::information(this, "Hoàn tất", QString("Đã quét xong %1 file.").arg(count));
    else QMessageBox::warning(this, "Cảnh báo", "Không tìm thấy file nào phù hợp!");
}

void MainWindow::parseBmgFile(const QString &filePath)
{
    // Hàm này giữ nguyên vì đọc file BMG rời bên ngoài ok
    std::vector<TranslationEntry> entries = m_bmgHandler.loadBmg(filePath);
    QString fileName = QFileInfo(filePath).fileName();

    for (const auto& entry : entries) {
        TranslationEntry newEntry = entry;
        newEntry.id = fileName + "_" + entry.id;
        m_model->appendEntry(newEntry);
    }
}

// --- HÀM NÀY ĐÃ ĐƯỢC VIẾT LẠI HOÀN TOÀN ĐỂ FIX LỖI 8272 ---
void MainWindow::parseArcFile(const QString &filePath)
{
    qDebug() << "Processing ARC:" << filePath;

    // Gọi TpDecoder để tự động giải nén Yaz0 và xử lý RARC Big Endian
    QList<TpFileEntry> files = TpDecoder::extractArc(filePath);

    if (files.isEmpty()) {
        qDebug() << "   -> Skipped: No files extracted or empty archive.";
        return;
    }

    QString arcName = QFileInfo(filePath).fileName();
    int bmgFoundCount = 0;

    // Duyệt qua các file đã giải nén từ ARC
    for (const auto& vf : files) {
        // Chỉ quan tâm file .bmg
        if (vf.fileName.endsWith(".bmg", Qt::CaseInsensitive)) {
            qDebug() << "   -> Found BMG:" << vf.fileName << "(Size:" << vf.data.size() << ")";

            // Load nội dung BMG từ RAM (vf.data)
            std::vector<TranslationEntry> entries = m_bmgHandler.loadBmgFromData(vf.data);

            for (const auto& entry : entries) {
                TranslationEntry newEntry = entry;
                // Tạo ID duy nhất: TenArc_TenFileBMG_ID
                newEntry.id = arcName + "_" + vf.fileName + "_" + entry.id;
                m_model->appendEntry(newEntry);
            }
            bmgFoundCount++;
        }
    }

    if (bmgFoundCount == 0) {
        qDebug() << "   -> No BMG files found inside this ARC.";
    }
}

// =========================================================
// TEXTURE & EDIT
// =========================================================
void MainWindow::on_actionImport_Font_triggered()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Chọn Font Texture", "", "Images (*.png *.jpg)");
    if (!fileName.isEmpty()) {
        QPixmap pixmap(fileName);
        if (!pixmap.isNull()) {
            ui->lblFontTexture->setPixmap(pixmap);
            ui->lblFontTexture->adjustSize();
            ui->Tab_action->setCurrentIndex(1);
        }
    }
}

void MainWindow::on_actionUndo_triggered() {
    if (auto *w = QApplication::focusWidget()) {
        if (auto *e = qobject_cast<QTextEdit*>(w)) e->undo();
        else if (auto *l = qobject_cast<QLineEdit*>(w)) l->undo();
    }
}
void MainWindow::on_actionRedo_triggered() {
    if (auto *w = QApplication::focusWidget()) {
        if (auto *e = qobject_cast<QTextEdit*>(w)) e->redo();
        else if (auto *l = qobject_cast<QLineEdit*>(w)) l->redo();
    }
}
void MainWindow::on_actionCut_triggered() {
    if (auto *w = QApplication::focusWidget()) {
        if (auto *e = qobject_cast<QTextEdit*>(w)) e->cut();
        else if (auto *l = qobject_cast<QLineEdit*>(w)) l->cut();
    }
}
void MainWindow::on_actionCopy_triggered() {
    if (auto *w = QApplication::focusWidget()) {
        if (auto *e = qobject_cast<QTextEdit*>(w)) e->copy();
        else if (auto *l = qobject_cast<QLineEdit*>(w)) l->copy();
    }
}
void MainWindow::on_actionPaste_triggered() {
    if (auto *w = QApplication::focusWidget()) {
        if (auto *e = qobject_cast<QTextEdit*>(w)) e->paste();
        else if (auto *l = qobject_cast<QLineEdit*>(w)) l->paste();
    }
}

void MainWindow::on_actionImport_TBL_triggered()
{
    QString fileName = QFileDialog::getOpenFileName(this, "Chọn file TBL", "", "Table Files (*.tbl *.txt)");
    if (fileName.isEmpty()) return;

    // --- CẬP NHẬT DANH SÁCH ENCODING ĐẦY ĐỦ ---
    QStringList encodings;
    encodings << "UTF-8"            // Chuẩn quốc tế (Mặc định)
              << "Windows-1252"     // Chuẩn Âu/Mỹ cũ (Tool cũ hay dùng)
              << "Shift-JIS"        // Chuẩn Nhật Bản
              << "UTF-16LE"         // Windows Unicode (Little Endian) <--- CÁI BẠN CẦN LÀ ĐÂY
              << "UTF-16BE"         // Mac/Java Unicode (Big Endian)
              << "UTF-32LE"         // 4 Byte (Hiếm gặp)
              << "UTF-32BE";        // 4 Byte (Hiếm gặp)

    bool ok;
    QString selectedEnc = QInputDialog::getItem(this, "Chọn Bảng Mã",
                                                "File TBL này dùng bảng mã gì?\n(Nếu file mở bằng Notepad thấy bình thường thì chọn UTF-16LE hoặc UTF-8)",
                                                encodings, 0, false, &ok);

    if (ok && !selectedEnc.isEmpty()) {
        TblManager::loadTbl(fileName, selectedEnc.toLatin1().constData());

        QMessageBox::information(this, "Thành công",
                                 "Đã nạp TBL với bảng mã: " + selectedEnc);
    }
}

void MainWindow::on_actionExport_BMG_triggered()
{
    // 1. Kiểm tra xem có dữ liệu chưa (Dùng qDebug để check xem nút có ăn không)
    qDebug() << "Nut Export da duoc bam!";

    if (m_model->rowCount() == 0) {
        QMessageBox::warning(this, "Cảnh báo", "Chưa có dữ liệu! Hãy Import folder game trước.");
        return;
    }

    // 2. Chọn thư mục để xuất file
    QString dirPath = QFileDialog::getExistingDirectory(this, "Chọn thư mục xuất file BMG", "");
    if (dirPath.isEmpty()) return;

    // 3. Gom nhóm dữ liệu theo tên file gốc
    // Map: <Tên file, Danh sách entry>
    QMap<QString, std::vector<TranslationEntry>> fileGroups;
    std::vector<TranslationEntry> allEntries = m_model->getEntries();

    for (const auto& entry : allEntries) {
        // ID mẫu: "bmgres1.arc_zel_01.bmg_MSG_0001"
        QString filename = "output.bmg"; // Mặc định

        // Logic tách tên file từ ID
        int bmgIdx = entry.id.indexOf(".bmg", 0, Qt::CaseInsensitive);
        if (bmgIdx != -1) {
            QString temp = entry.id.left(bmgIdx + 4); // Lấy đến hết .bmg
            int arcIdx = temp.lastIndexOf("_", bmgIdx); // Tìm dấu _ gần nhất trước .bmg
            if (arcIdx != -1) {
                // Lấy từ sau dấu _ đến hết. VD: zel_01.bmg
                filename = temp.mid(arcIdx + 1);
            } else {
                filename = temp;
            }
        }

        fileGroups[filename].push_back(entry);
    }

    // 4. Thực hiện Export
    int count = 0;
    for (auto it = fileGroups.begin(); it != fileGroups.end(); ++it) {
        QString fullPath = dirPath + "/" + it.key();

        // Gọi hàm exportBmg đã viết trong BmgHandler
        if (m_bmgHandler.exportBmg(fullPath, it.value())) {
            count++;
            qDebug() << "Exported:" << fullPath;
        }
    }

    QMessageBox::information(this, "Hoàn tất", QString("Đã xuất %1 file vào thư mục:\n%2").arg(count).arg(dirPath));
}
