#include "stdafx.h"
#include "AccountManagerWindow.h"
#include "AccountBridge.h"

#include <QComboBox>
#include <QFileDialog>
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

	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法读取快照账号。请从箱列表右键选择“账号管理”。", true);
		return;
	}

	SetStatus("正在读取快照与各快照内账号...");
	QJsonObject Result = ExecCommand(QStringList() << "account" << "snapshots" << Box);
	if (Result.isEmpty())
		return;

	QString CurrentId = Result["current"].toString();
	QJsonArray Snaps = Result["snapshots"].toArray();
	int iAccounts = 0;
	for (int i = 0; i < Snaps.size(); ++i) {
		QJsonObject Snap = Snaps[i].toObject();

		QString SnapLabel = Snap["name"].toString();
		if (Snap["isCurrent"].toBool())
			SnapLabel += QString("  [当前]");
		if (Snap["accounts"].toArray().isEmpty())
			SnapLabel += QString("  （干净基础）");

		QTreeWidgetItem* pSnapItem = new QTreeWidgetItem(m_pSnapTree);
		pSnapItem->setText(0, SnapLabel);
		pSnapItem->setData(0, Qt::UserRole, QString("snap:%1").arg(Snap["id"].toString()));
		QFont SnapFont = pSnapItem->font(0);
		SnapFont.setBold(true);
		pSnapItem->setFont(0, SnapFont);

		QJsonArray Accs = Snap["accounts"].toArray();
		for (int j = 0; j < Accs.size(); ++j) {
			QJsonObject Acc = Accs[j].toObject();
			QTreeWidgetItem* pAccItem = new QTreeWidgetItem(pSnapItem);
			pAccItem->setText(0, QString("  ├ 快照%1").arg(Snap["id"].toString()));
			pAccItem->setText(1, Acc["displayName"].toString());
			pAccItem->setText(2, Acc["phone"].toString());
			pAccItem->setText(3, Acc["hash"].toString().left(8));
			pAccItem->setText(4, Acc["files"].toString());
			pAccItem->setText(5, FormatSize64(Acc["bytes"].toVariant().toLongLong()));
			pAccItem->setText(6, Snap["isCurrent"].toBool() ? "当前所在" : "已封存");
			// UserRole 存 hash，第二级存快照 id（用于 --snapshot 打包）
			pAccItem->setData(0, Qt::UserRole, Acc["hash"].toString());
			pAccItem->setData(0, Qt::UserRole + 1, Snap["id"].toString());
			iAccounts++;
		}
	}
	m_pSnapTree->expandAll();
	m_pSnapTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("快照读取完成：%1 个快照，共发现 %2 个账号。").arg(Snaps.size()).arg(iAccounts));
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

		QString NameLabel = Entry.Name;
		QString Hash = Acc["hash"].toString();
		if (HashCount.value(Hash) > 1)
			NameLabel += QString("  （同数据 ×%1）").arg(HashCount.value(Hash));

		QTreeWidgetItem* pItem = new QTreeWidgetItem(m_pPackageTree);
		pItem->setText(0, NameLabel);
		pItem->setText(1, Entry.DisplayName);
		pItem->setText(2, Entry.Phone);
		pItem->setText(3, Entry.Version);
		pItem->setText(4, Entry.Date);
		pItem->setText(5, FormatSize64(Entry.Bytes));
		pItem->setText(6, Entry.PasswordHint);
		pItem->setData(0, Qt::UserRole, Entry.Name);
	}

	m_pPackageTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("账号包列表读取完成，共 %1 个包。").arg(Accounts.size()));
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
