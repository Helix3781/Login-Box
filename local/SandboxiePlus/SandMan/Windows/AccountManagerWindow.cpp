#include "stdafx.h"
#include "AccountManagerWindow.h"
#include "AccountBridge.h"

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

static QString FormatSize64(qint64 Bytes)
{
	if (Bytes < 0)
		return QString();
	if (Bytes < 1024)
		return QString::number(Bytes) + " B";
	double Value = (double)Bytes / 1024.0;
	if (Value < 1024.0)
		return QString::number(Value, 'f', 1) + " KB";
	Value /= 1024.0;
	if (Value < 1024.0)
		return QString::number(Value, 'f', 1) + " MB";
	Value /= 1024.0;
	return QString::number(Value, 'f', 1) + " GB";
}

CAccountManagerWindow::CAccountManagerWindow(const QString& BoxName, QWidget* parent)
	: QDialog(parent)
{
	m_BoxName = BoxName;
	m_pBridge = new CAccountBridge(this);

	setWindowTitle(m_BoxName.isEmpty() ? "账号管理" : QString("账号管理 - %1").arg(m_BoxName));

	BuildLayout();

	resize(780, 520);

	OnRefresh();
}

CAccountManagerWindow::~CAccountManagerWindow()
{
}

void CAccountManagerWindow::ShowAccountManager(const QString& BoxName, QWidget* parent)
{
	CAccountManagerWindow Window(BoxName, parent);
	Window.exec();
}

void CAccountManagerWindow::BuildLayout()
{
	QWidget* pTop = new QWidget(this);
	QHBoxLayout* pTopLayout = new QHBoxLayout(pTop);
	pTopLayout->setContentsMargins(0, 0, 0, 0);
	pTopLayout->addWidget(new QLabel("隔离箱：", pTop));

	m_pBoxCombo = new QComboBox(pTop);
	if (!m_BoxName.isEmpty())
		m_pBoxCombo->addItem(m_BoxName);
	else
		m_pBoxCombo->addItem("（自动探测）");
	m_pBoxCombo->setEnabled(false);
	pTopLayout->addWidget(m_pBoxCombo);

	QPushButton* pRefresh = new QPushButton("刷新", pTop);
	connect(pRefresh, &QPushButton::clicked, this, &CAccountManagerWindow::OnRefresh);
	pTopLayout->addWidget(pRefresh);
	pTopLayout->addStretch(1);

	m_pTabs = new QTabWidget(this);

	m_pSnapTree = new QTreeWidget(m_pTabs);
	m_pSnapTree->setAlternatingRowColors(true);
	m_pSnapTree->setHeaderLabels(QStringList()
		<< "快照" << "账号" << "手机号" << "Hash" << "文件数" << "大小" << "状态");
	m_pTabs->addTab(m_pSnapTree, "快照账号");

	m_pAccountTree = new QTreeWidget(m_pTabs);
	m_pAccountTree->setRootIsDecorated(false);
	m_pAccountTree->setAlternatingRowColors(true);
	m_pAccountTree->setHeaderLabels(QStringList()
		<< "显示名" << "手机号" << "Hash" << "文件数" << "大小");
	m_pTabs->addTab(m_pAccountTree, "箱内账号");

	m_pPackageTree = new QTreeWidget(m_pTabs);
	m_pPackageTree->setRootIsDecorated(false);
	m_pPackageTree->setAlternatingRowColors(true);
	m_pPackageTree->setHeaderLabels(QStringList()
		<< "包名" << "显示名" << "手机号" << "版本" << "日期" << "大小" << "密码提示");
	m_pTabs->addTab(m_pPackageTree, "账号包");

	// V3 操作链：比较 -> 绑定 -> 提取（位于快照账号 Tab 下方的独立一行）
	QHBoxLayout* pSnapRow = new QHBoxLayout();
	m_pBtnCompare = new QPushButton("比较", this);
	connect(m_pBtnCompare, &QPushButton::clicked, this, &CAccountManagerWindow::OnCompareSnapshots);
	pSnapRow->addWidget(m_pBtnCompare);

	m_pBtnBind = new QPushButton("绑定", this);
	connect(m_pBtnBind, &QPushButton::clicked, this, &CAccountManagerWindow::OnBindAccount);
	m_pBtnBind->setEnabled(false); // 需先比较出账号
	pSnapRow->addWidget(m_pBtnBind);

	m_pBtnExtract = new QPushButton("提取", this);
	connect(m_pBtnExtract, &QPushButton::clicked, this, &CAccountManagerWindow::OnExtractAccount);
	m_pBtnExtract->setEnabled(false); // 需先绑定账号信息
	pSnapRow->addWidget(m_pBtnExtract);
	pSnapRow->addStretch(1);

	QHBoxLayout* pRow1 = new QHBoxLayout();
	m_pBtnSaveSnap = new QPushButton("保存选中快照账号为包", this);
	connect(m_pBtnSaveSnap, &QPushButton::clicked, this, &CAccountManagerWindow::OnSaveSnapshot);
	pRow1->addWidget(m_pBtnSaveSnap);

	m_pBtnSave = new QPushButton("保存选中账号为包", this);
	connect(m_pBtnSave, &QPushButton::clicked, this, &CAccountManagerWindow::OnSaveAccount);
	pRow1->addWidget(m_pBtnSave);

	m_pBtnSwitch = new QPushButton("切换到此包", this);
	connect(m_pBtnSwitch, &QPushButton::clicked, this, &CAccountManagerWindow::OnSwitchPackage);
	pRow1->addWidget(m_pBtnSwitch);

	m_pBtnExport = new QPushButton("导出", this);
	connect(m_pBtnExport, &QPushButton::clicked, this, &CAccountManagerWindow::OnExportPackage);
	pRow1->addWidget(m_pBtnExport);

	m_pBtnImport = new QPushButton("导入", this);
	connect(m_pBtnImport, &QPushButton::clicked, this, &CAccountManagerWindow::OnImportPackage);
	pRow1->addWidget(m_pBtnImport);

	m_pBtnDelete = new QPushButton("删除此包", this);
	connect(m_pBtnDelete, &QPushButton::clicked, this, &CAccountManagerWindow::OnDeletePackage);
	pRow1->addWidget(m_pBtnDelete);
	pRow1->addStretch(1);

	QHBoxLayout* pRow2 = new QHBoxLayout();
	m_pBtnPrepare = new QPushButton("升级准备", this);
	connect(m_pBtnPrepare, &QPushButton::clicked, this, &CAccountManagerWindow::OnUpgradePrepare);
	pRow2->addWidget(m_pBtnPrepare);

	m_pBtnFinish = new QPushButton("升级核对", this);
	connect(m_pBtnFinish, &QPushButton::clicked, this, &CAccountManagerWindow::OnUpgradeFinish);
	pRow2->addWidget(m_pBtnFinish);
	pRow2->addStretch(1);

	m_pStatus = new QLabel("就绪", this);
	m_pStatus->setWordWrap(true);

	QVBoxLayout* pMain = new QVBoxLayout(this);
	pMain->addWidget(pTop);
	pMain->addWidget(m_pTabs, 1);
	pMain->addLayout(pSnapRow);
	pMain->addLayout(pRow1);
	pMain->addLayout(pRow2);
	pMain->addWidget(m_pStatus);
}

void CAccountManagerWindow::SetStatus(const QString& Text, bool bError)
{
	m_pStatus->setStyleSheet(bError ? "color: #c00000;" : "");
	m_pStatus->setText(Text);
}

QString CAccountManagerWindow::CurrentBoxName() const
{
	return m_BoxName;
}

QString CAccountManagerWindow::SelectedAccountHash() const
{
	QTreeWidgetItem* pItem = m_pAccountTree->currentItem();
	if (!pItem)
		return QString();
	return pItem->data(0, Qt::UserRole).toString();
}

QString CAccountManagerWindow::SelectedPackageName() const
{
	QTreeWidgetItem* pItem = m_pPackageTree->currentItem();
	if (!pItem)
		return QString();
	return pItem->data(0, Qt::UserRole).toString();
}

QJsonObject CAccountManagerWindow::ExecCommand(const QStringList& Args, const QString& Password)
{
	QString Error;
	QJsonObject Result = m_pBridge->RunSync(Args, &Error, Password);
	if (!Error.isEmpty()) {
		SetStatus(Error, true);
		return QJsonObject();
	}
	return Result;
}

void CAccountManagerWindow::OnRefresh()
{
	LoadPackages();
	LoadAccounts();
	LoadSnapshots();
}

void CAccountManagerWindow::LoadSnapshots()
{
	m_pSnapTree->clear();

	// 每次刷新都重置比较/绑定/提取链路状态，避免跨箱误用旧的 base/live/hash
	m_Snapshots = QJsonArray();
	m_DiffAccounts = QJsonArray();
	m_BaseId.clear();
	m_LiveId.clear();
	m_BoundHash.clear();
	m_BoundDisplayName.clear();
	m_BoundPhone.clear();
	m_pBtnBind->setEnabled(false);
	m_pBtnExtract->setEnabled(false);

	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法读取账号信息。请从箱列表右键选择“账号管理”。", true);
		return;
	}

	SetStatus("正在读取本体与账号（快照聚合）...");
	QJsonObject Result = ExecCommand(QStringList() << "account" << "snapshots" << Box);
	if (Result.isEmpty())
		return;

	// V3：后端返回 1 个 base + 按 hash 去重的 accounts；snapshots 仅保留作快照明细
	m_Snapshots = Result["snapshots"].toArray();
	m_LiveId = Result["current"].toString();
	QJsonObject Base = Result["base"].toObject();
	m_BaseId = Base["id"].toString();
	if (m_BaseId.isEmpty() && !m_Snapshots.isEmpty())
		m_BaseId = m_Snapshots.first().toObject()["id"].toString();

	QString BaseName = Base["name"].toString();
	if (BaseName.isEmpty())
		BaseName = "本体";
	QString BaseLabel = QString("本体：%1").arg(BaseName);
	if (Base["isCurrent"].toBool() || (!m_LiveId.isEmpty() && m_BaseId == m_LiveId))
		BaseLabel += "  [当前]";

	QTreeWidgetItem* pBaseItem = new QTreeWidgetItem(m_pSnapTree);
	pBaseItem->setText(0, BaseLabel);
	pBaseItem->setData(0, Qt::UserRole, "base");
	QFont BaseFont = pBaseItem->font(0);
	BaseFont.setBold(true);
	pBaseItem->setFont(0, BaseFont);

	QJsonArray Accs = Result["accounts"].toArray();
	for (int i = 0; i < Accs.size(); ++i) {
		QJsonObject Acc = Accs[i].toObject();

		QString SourceId = Acc["sourceSnapshot"].toString();
		QString SourceName = Acc["sourceSnapshotName"].toString();

		QTreeWidgetItem* pAccItem = new QTreeWidgetItem(pBaseItem);
		pAccItem->setText(0, QString("  ├ 来源快照 %1").arg(SourceId.isEmpty() ? "-" : SourceId));
		pAccItem->setText(1, Acc["displayName"].toString());
		pAccItem->setText(2, Acc["phone"].toString());
		pAccItem->setText(3, Acc["hash"].toString().left(8));
		pAccItem->setText(4, QString::number(Acc["files"].toVariant().toLongLong()));
		pAccItem->setText(5, FormatSize64(Acc["bytes"].toVariant().toLongLong()));
		QString State = Acc["inUse"].toBool() ? "在用" : "已封存";
		if (!SourceName.isEmpty())
			State += QString(" · %1").arg(SourceName);
		pAccItem->setText(6, State);
		// UserRole 存 hash，UserRole+1 存来源快照 id（兼容“保存选中快照账号为包”）
		pAccItem->setData(0, Qt::UserRole, Acc["hash"].toString());
		pAccItem->setData(0, Qt::UserRole + 1, SourceId);
	}

	// 折叠的“快照明细”：仅展示原始 snapshots，账号已在上方按 hash 聚合呈现
	QTreeWidgetItem* pDetailRoot = new QTreeWidgetItem(m_pSnapTree);
	pDetailRoot->setText(0, "快照明细（原始）");
	pDetailRoot->setData(0, Qt::UserRole, "details");
	for (int i = 0; i < m_Snapshots.size(); ++i) {
		QJsonObject Snap = m_Snapshots[i].toObject();
		QTreeWidgetItem* pSnapItem = new QTreeWidgetItem(pDetailRoot);
		pSnapItem->setText(0, QString("快照 %1：%2")
			.arg(Snap["id"].toString()).arg(Snap["name"].toString()));
		pSnapItem->setText(6, Snap["isCurrent"].toBool() ? "当前" : "");
		pSnapItem->setData(0, Qt::UserRole, QString("snap:%1").arg(Snap["id"].toString()));
	}
	pDetailRoot->setExpanded(false);
	pBaseItem->setExpanded(true);

	m_pSnapTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("1 个本体 · %1 个账号（已去重）").arg(Accs.size()));
}

QString CAccountManagerWindow::SelectedSnapshot() const
{
	QTreeWidgetItem* pItem = m_pSnapTree->currentItem();
	if (!pItem)
		return QString();
	QString Hash = pItem->data(0, Qt::UserRole).toString();
	if (Hash.isEmpty() || Hash.startsWith("snap:"))
		return QString();
	return pItem->data(0, Qt::UserRole + 1).toString();
}

void CAccountManagerWindow::OnSaveSnapshot()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法保存快照账号。", true);
		return;
	}

	QTreeWidgetItem* pItem = m_pSnapTree->currentItem();
	if (!pItem) {
		SetStatus("请先在“快照账号”页选择一个账号。", true);
		return;
	}
	QString Hash = pItem->data(0, Qt::UserRole).toString();
	QString SnapshotId = pItem->data(0, Qt::UserRole + 1).toString();
	if (Hash.isEmpty() || Hash.startsWith("snap:") || SnapshotId.isEmpty()) {
		SetStatus("请选择快照下的账号行（而不是快照标题行）。", true);
		return;
	}

	bool bOk = false;
	QString Password = QInputDialog::getText(this, "保存快照账号为包",
		QString("将快照 %1 中的账号 %2 保存为账号包（无需切换快照、无需停止隔离箱），密码（可选，留空则明文包）：")
			.arg(SnapshotId).arg(pItem->text(1)),
		QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	QStringList Args;
	Args << "account" << "save" << Box << Hash << "--snapshot" << SnapshotId;

	SetStatus("正在从快照保存账号为包...");
	QJsonObject Result = ExecCommand(Args, Password);
	if (Result.isEmpty())
		return;

	SetStatus(QString("快照 %1 的账号 %2 已保存为账号包。").arg(SnapshotId).arg(Hash.left(8)));
	LoadPackages();
}

void CAccountManagerWindow::LoadAccounts()
{
	m_pAccountTree->clear();

	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法探测箱内账号。请从箱列表中选择一个隔离箱后再打开账号管理。", true);
		return;
	}

	SetStatus("正在探测箱内账号...");
	QJsonObject Result = ExecCommand(QStringList() << "account" << "discover" << Box);
	if (Result.isEmpty())
		return;

	QJsonArray Accounts = Result["accounts"].toArray();
	for (int i = 0; i < Accounts.size(); ++i) {
		QJsonObject Acc = Accounts[i].toObject();

		SAccountEntry Entry;
		Entry.Hash = Acc["hash"].toString();
		Entry.DisplayName = Acc["displayName"].toString();
		Entry.Phone = Acc["phone"].toString();
		Entry.Files = Acc["files"].toVariant().toLongLong();
		Entry.Bytes = Acc["bytes"].toVariant().toLongLong();

		QTreeWidgetItem* pItem = new QTreeWidgetItem(m_pAccountTree);
		pItem->setText(0, Entry.DisplayName);
		pItem->setText(1, Entry.Phone);
		pItem->setText(2, Entry.Hash.left(8));
		pItem->setText(3, QString::number(Entry.Files));
		pItem->setText(4, FormatSize64(Entry.Bytes));
		pItem->setData(0, Qt::UserRole, Entry.Hash);
	}

	m_pAccountTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("箱内账号探测完成，共 %1 个账号。").arg(Accounts.size()));
}

void CAccountManagerWindow::LoadPackages()
{
	m_pPackageTree->clear();

	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法读取账号包。请从箱列表右键选择“账号管理”。", true);
		return;
	}

	SetStatus("正在读取账号包列表...");
	QJsonObject Result = ExecCommand(QStringList() << "account" << "list" << "--box" << Box);
	if (Result.isEmpty())
		return;

	QJsonArray Accounts = Result["accounts"].toArray();
	int nInUse = 0;

	// 同一 hash 可能有多份包（手工包 + restore 前自动备份），先统计用于标注
	QMap<QString, int> HashCount;
	for (int i = 0; i < Accounts.size(); ++i)
		HashCount[Accounts[i].toObject()["hash"].toString()]++;

	for (int i = 0; i < Accounts.size(); ++i) {
		QJsonObject Acc = Accounts[i].toObject();

		SAccountEntry Entry;
		Entry.Name = Acc["name"].toString();
		Entry.DisplayName = Acc["displayName"].toString();
		Entry.Phone = Acc["phone"].toString();
		Entry.Version = Acc["version"].toString();
		Entry.Date = Acc["date"].toString();
		Entry.PasswordHint = Acc["passwordHint"].toString();
		Entry.Bytes = Acc["bytes"].toVariant().toLongLong();
		Entry.InUse = Acc["inUse"].toBool();

		QString NameLabel = Entry.Name;
		QString Hash = Acc["hash"].toString();
		if (HashCount.value(Hash) > 1)
			NameLabel += QString("  （同数据 ×%1）").arg(HashCount.value(Hash));
		if (Entry.InUse) {
			NameLabel += "  [在用]";
			++nInUse;
		}

		QTreeWidgetItem* pItem = new QTreeWidgetItem(m_pPackageTree);
		pItem->setText(0, NameLabel);
		pItem->setText(1, Entry.DisplayName);
		pItem->setText(2, Entry.Phone);
		pItem->setText(3, Entry.Version);
		pItem->setText(4, Entry.Date);
		pItem->setText(5, FormatSize64(Entry.Bytes));
		pItem->setText(6, Entry.PasswordHint);
		pItem->setData(0, Qt::UserRole, Entry.Name);
		pItem->setData(0, Qt::UserRole + 1, Entry.InUse);
		if (Entry.InUse) {
			// 在用包整行浅蓝底，和名称列的 [在用] 标记呼应
			for (int col = 0; col < 7; ++col)
				pItem->setBackground(col, QBrush(QColor("#e8f4ff")));
		}
	}

	m_pPackageTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("账号包列表读取完成，共 %1 个包（在用 %2 个）")
		.arg(Accounts.size()).arg(nInUse));
}

void CAccountManagerWindow::OnSaveAccount()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法保存账号。", true);
		return;
	}

	QString Hash = SelectedAccountHash();
	if (Hash.isEmpty()) {
		SetStatus("请先在“箱内账号”页选择一个账号。", true);
		return;
	}

	bool bOk = false;
	QString Password = QInputDialog::getText(this, "保存账号为包",
		QString("将账号 %1 保存为账号包，密码（可选，留空则明文包）：").arg(Hash.left(8)),
		QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	QStringList Args;
	Args << "account" << "save" << Box << Hash;

	SetStatus("正在保存账号为包...");
	QJsonObject Result = ExecCommand(Args, Password);
	if (Result.isEmpty())
		return;

	SetStatus(QString("账号 %1 已保存为账号包。").arg(Hash.left(8)));
	LoadPackages();
}

void CAccountManagerWindow::OnSwitchPackage()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法切换账号。", true);
		return;
	}

	QString Name = SelectedPackageName();
	if (Name.isEmpty()) {
		SetStatus("请先在“账号包”页选择一个账号包。", true);
		return;
	}

	if (QMessageBox::question(this, "LoginBox",
		QString("切换到账号包“%1”将停止该隔离箱中的所有进程，并清空当前登录的账号，是否继续？").arg(Name),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	bool bOk = false;
	QString Password = QInputDialog::getText(this, "切换账号",
		"密码（可选，留空则明文包）：", QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	SetStatus("正在切换账号（停箱并恢复账号包），请耐心等待...");
	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "restore" << Box << Name << "--wait-ms" << "15000", Password);
	if (Result.isEmpty())
		return;

	SetStatus(QString("账号包“%1”已恢复到隔离箱“%2”。").arg(Name).arg(Box));
	LoadAccounts();
}

void CAccountManagerWindow::OnExportPackage()
{
	QString Name = SelectedPackageName();
	if (Name.isEmpty()) {
		SetStatus("请先在“账号包”页选择一个账号包。", true);
		return;
	}

	QString FilePath = QFileDialog::getSaveFileName(this, "选择导出位置", QString());
	if (FilePath.isEmpty())
		return;

	bool bOk = false;
	QString Password = QInputDialog::getText(this, "导出账号包",
		"密码（可选，留空则明文包）：", QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法导出账号包。", true);
		return;
	}

	SetStatus("正在导出账号包...");
	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "export" << Name << "--out" << FilePath << "--box" << Box, Password);
	if (Result.isEmpty())
		return;

	SetStatus(QString("账号包“%1”已导出到：%2").arg(Name).arg(FilePath));
}

void CAccountManagerWindow::OnImportPackage()
{
	QString FilePath = QFileDialog::getOpenFileName(this, "选择要导入的账号包文件");
	if (FilePath.isEmpty())
		return;

	bool bOk = false;
	QString Password = QInputDialog::getText(this, "导入账号包",
		"密码（可选，留空则明文包）：", QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法导入账号包。", true);
		return;
	}

	SetStatus("正在导入账号包...");
	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "import" << FilePath << "--box" << Box, Password);
	if (Result.isEmpty())
		return;

	SetStatus(QString("账号包已从 %1 导入。").arg(FilePath));
	LoadPackages();
}

// 删除：二次确认后调 account delete（不调 force），后端会先备份到 _deleted_packages
void CAccountManagerWindow::OnDeletePackage()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法删除账号包。", true);
		return;
	}

	QString Name = SelectedPackageName();
	if (Name.isEmpty()) {
		SetStatus("请先在“账号包”页选择一个账号包。", true);
		return;
	}

	QTreeWidgetItem* pItem = m_pPackageTree->currentItem();
	if (pItem && pItem->data(0, Qt::UserRole + 1).toBool()) {
		QMessageBox::warning(this, "LoginBox",
			QString("账号包“%1”正在使用中，不能删除。请先切换到其它账号包。").arg(Name));
		SetStatus(QString("账号包“%1”在用，删除已取消。").arg(Name), true);
		return;
	}

	if (QMessageBox::question(this, "LoginBox",
		QString("将删除账号包 %1 及其 .7z/.meta；删除前会自动复制到 _deleted_packages 备份目录。此操作不可撤销。").arg(Name),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	SetStatus(QString("正在删除账号包“%1”...").arg(Name));
	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "delete" << Name << "--box" << Box);
	if (Result.isEmpty())
		return;

	LoadPackages();
	SetStatus(QString("账号包“%1”已删除（删除前已自动备份到 _deleted_packages）。").arg(Name));
}

void CAccountManagerWindow::OnUpgradePrepare()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法执行升级准备。", true);
		return;
	}

	if (QMessageBox::question(this, "LoginBox",
		QString("升级准备将为隔离箱“%1”备份全部账号并留存当前本体快照，之后您可自行升级软件本体（账号数据不受影响）。是否继续？").arg(Box),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	bool bOk = false;
	QString Version = QInputDialog::getText(this, "升级准备",
		"请输入目标版本号：", QLineEdit::Normal, QString(), &bOk);
	if (!bOk || Version.isEmpty()) {
		if (bOk)
			SetStatus("目标版本号不能为空。", true);
		return;
	}

	QString Password = QInputDialog::getText(this, "升级准备",
		"请输入账号密码：", QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	SetStatus("正在执行升级准备，请耐心等待...");
	QJsonObject Result = ExecCommand(QStringList()
		<< "upgrade" << Box << "prepare" << "--version" << Version
		<< "--wait-ms" << "15000", Password);
	if (Result.isEmpty())
		return;

	SetStatus(QString("隔离箱“%1”升级准备完成（目标版本 %2）。").arg(Box).arg(Version));
}

void CAccountManagerWindow::OnUpgradeFinish()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法执行升级核对。", true);
		return;
	}

	if (QMessageBox::question(this, "LoginBox",
		QString("升级核对将校验隔离箱“%1”的升级结果，是否继续？").arg(Box),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	SetStatus("正在执行升级核对，请耐心等待...");
	QJsonObject Result = ExecCommand(QStringList()
		<< "upgrade" << Box << "finish");
	if (Result.isEmpty())
		return;

	SetStatus(QString("隔离箱“%1”升级核对完成。").arg(Box));
}

// 比较：选基准/目标快照 -> account diff -> 弹窗列出白名单内的候选差异文件与账号
void CAccountManagerWindow::OnCompareSnapshots()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法比较快照。", true);
		return;
	}
	if (m_Snapshots.isEmpty()) {
		SetStatus("请先刷新“快照账号”页，再执行比较。", true);
		return;
	}

	QStringList SnapChoices;
	QString BaseChoice, LiveChoice;
	for (int i = 0; i < m_Snapshots.size(); ++i) {
		QJsonObject Snap = m_Snapshots[i].toObject();
		QString Id = Snap["id"].toString();
		QString Label = QString("快照 %1：%2").arg(Id).arg(Snap["name"].toString());
		SnapChoices.append(Label);
		if (Id == m_BaseId)
			BaseChoice = Label;
		if (Id == m_LiveId)
			LiveChoice = Label;
	}
	if (SnapChoices.isEmpty()) {
		SetStatus("没有可比较的快照，请先刷新。", true);
		return;
	}
	if (BaseChoice.isEmpty())
		BaseChoice = SnapChoices.first();
	if (LiveChoice.isEmpty())
		LiveChoice = SnapChoices.last();

	bool bOk = false;
	QString SelectedBase = QInputDialog::getItem(this, "比较快照",
		"选择基准快照（本体）：", SnapChoices, SnapChoices.indexOf(BaseChoice), false, &bOk);
	if (!bOk || SelectedBase.isEmpty())
		return;
	QString SelectedLive = QInputDialog::getItem(this, "比较快照",
		"选择目标快照（当前）：", SnapChoices, SnapChoices.indexOf(LiveChoice), false, &bOk);
	if (!bOk || SelectedLive.isEmpty())
		return;

	// 由展示文案反查快照 id（文案由 id + name 拼出，不会传回后端原文）
	QString NewBase, NewLive;
	for (int i = 0; i < m_Snapshots.size(); ++i) {
		QJsonObject Snap = m_Snapshots[i].toObject();
		QString Label = QString("快照 %1：%2").arg(Snap["id"].toString()).arg(Snap["name"].toString());
		if (Label == SelectedBase)
			NewBase = Snap["id"].toString();
		if (Label == SelectedLive)
			NewLive = Snap["id"].toString();
	}
	if (NewBase.isEmpty() || NewLive.isEmpty()) {
		SetStatus("快照选择无效，请重试。", true);
		return;
	}
	m_BaseId = NewBase;
	m_LiveId = NewLive;

	SetStatus("正在比较快照，筛选账号信息文件差异...");
	// account diff <box> <base-id> <live-id>
	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "diff" << Box << m_BaseId << m_LiveId);
	if (Result.isEmpty())
		return;

	m_DiffAccounts = Result["accountsInDiff"].toArray();
	m_BoundHash.clear();
	m_BoundDisplayName.clear();
	m_BoundPhone.clear();
	m_pBtnExtract->setEnabled(false);
	m_pBtnBind->setEnabled(!m_DiffAccounts.isEmpty());

	QStringList Detail;
	Detail << QString("差异统计：新增 %1 / 删除 %2 / 修改 %3")
		.arg(Result["added"].toVariant().toInt())
		.arg(Result["removed"].toVariant().toInt())
		.arg(Result["changed"].toVariant().toInt());
	Detail << QString("候选账号信息文件：%1 个，合计 %2")
		.arg(Result["candidateCount"].toVariant().toInt())
		.arg(FormatSize64(Result["candidateBytes"].toVariant().toLongLong()));
	Detail << "--- 差异文件路径（白名单内）---";
	QJsonArray Paths = Result["candidatePaths"].toArray();
	const int MaxShown = qMin(Paths.size(), 500);
	for (int i = 0; i < MaxShown; ++i)
		Detail << QString("%1. %2").arg(i + 1).arg(Paths[i].toString());
	if (Paths.size() > MaxShown)
		Detail << QString("…（共 %1 条，仅显示前 %2 条）").arg(Paths.size()).arg(MaxShown);
	Detail << "--- 差异中的账号 ---";
	for (int i = 0; i < m_DiffAccounts.size(); ++i) {
		QJsonObject Acc = m_DiffAccounts[i].toObject();
		Detail << QString("%1 | %2 | %3 | %4 个文件 | %5")
			.arg(Acc["displayName"].toString())
			.arg(Acc["phone"].toString())
			.arg(Acc["hash"].toString())
			.arg(Acc["files"].toVariant().toInt())
			.arg(FormatSize64(Acc["bytes"].toVariant().toLongLong()));
	}
	if (m_DiffAccounts.isEmpty())
		Detail << "（无）";

	QMessageBox Msg(this);
	Msg.setIcon(QMessageBox::Information);
	Msg.setWindowTitle("快照比较结果");
	Msg.setText(QString("基准快照：%1\n目标快照：%2\n候选账号信息文件：%3 个，账号：%4 个")
		.arg(m_BaseId).arg(m_LiveId)
		.arg(Result["candidateCount"].toVariant().toInt())
		.arg(m_DiffAccounts.size()));
	Msg.setDetailedText(Detail.join("\n"));
	Msg.exec();

	SetStatus(QString("比较完成：%1 个候选账号信息文件，%2 个账号可绑定。")
		.arg(Result["candidateCount"].toVariant().toInt()).arg(m_DiffAccounts.size()));
}

// 绑定：从比较结果里选账号 -> account bind -> 记住 hash 并启用“提取”
void CAccountManagerWindow::OnBindAccount()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法绑定账号信息。", true);
		return;
	}
	if (m_BaseId.isEmpty() || m_LiveId.isEmpty()) {
		SetStatus("请先执行“比较”，再绑定账号信息。", true);
		return;
	}
	if (m_DiffAccounts.isEmpty()) {
		SetStatus("比较结果中没有可绑定的账号。", true);
		return;
	}

	QStringList Choices;
	for (int i = 0; i < m_DiffAccounts.size(); ++i) {
		QJsonObject Acc = m_DiffAccounts[i].toObject();
		Choices << QString("%1 / %2 / %3")
			.arg(Acc["displayName"].toString())
			.arg(Acc["phone"].toString())
			.arg(Acc["hash"].toString().left(8));
	}

	bool bOk = false;
	QString Choice = QInputDialog::getItem(this, "绑定账号信息",
		"选择要绑定的账号：", Choices, 0, false, &bOk);
	if (!bOk || Choice.isEmpty())
		return;
	int Index = Choices.indexOf(Choice);
	if (Index < 0 || Index >= m_DiffAccounts.size())
		return;
	QJsonObject Acc = m_DiffAccounts[Index].toObject();
	QString Hash = Acc["hash"].toString();
	if (Hash.isEmpty()) {
		SetStatus("所选账号缺少 hash，无法绑定。", true);
		return;
	}

	SetStatus("正在绑定账号信息...");
	// account bind <box> <base-id> <live-id> <hash>
	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "bind" << Box << m_BaseId << m_LiveId << Hash);
	if (Result.isEmpty())
		return;

	m_BoundHash = Result["hash"].toString();
	if (m_BoundHash.isEmpty())
		m_BoundHash = Hash;
	m_BoundDisplayName = Result["displayName"].toString();
	if (m_BoundDisplayName.isEmpty())
		m_BoundDisplayName = Acc["displayName"].toString();
	m_BoundPhone = Result["phone"].toString();
	if (m_BoundPhone.isEmpty())
		m_BoundPhone = Acc["phone"].toString();

	m_pBtnExtract->setEnabled(!m_BoundHash.isEmpty());
	SetStatus(QString("已绑定账号信息：%1/%2").arg(m_BoundDisplayName).arg(m_BoundPhone));
}

// 提取：account extract -> 生成账号信息文件 -> 刷新账号包列表并报包大小
void CAccountManagerWindow::OnExtractAccount()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法提取账号信息文件。", true);
		return;
	}
	if (m_BoundHash.isEmpty() || m_BaseId.isEmpty() || m_LiveId.isEmpty()) {
		SetStatus("请先比较并绑定账号信息，再执行提取。", true);
		return;
	}

	bool bOk = false;
	QString Password = QInputDialog::getText(this, "提取账号信息文件",
		QString("密码（可选，留空则明文包）："), QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	SetStatus("正在提取账号信息文件...");
	// account extract <box> <base-id> <live-id> <hash>（密码走环境变量，不进 argv）
	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "extract" << Box << m_BaseId << m_LiveId << m_BoundHash, Password);
	if (Result.isEmpty())
		return;

	// LoadPackages() 会改写状态栏，因此包大小提示必须放在它之后
	LoadPackages();
	QString FileName = Result["file"].toString();
	qint64 Bytes = Result["bytes"].toVariant().toLongLong();
	SetStatus(QString("已提取账号信息文件：%1（%2）").arg(FileName).arg(FormatSize64(Bytes)));
}
