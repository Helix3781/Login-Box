#include "stdafx.h"
#include "AccountManagerWindow.h"
#include "AccountBridge.h"

#include <QBrush>
#include <QCheckBox>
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
#include <QProgressBar>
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
		<< "本体 / 运行态 / 账号 / 快照" << "账号" << "手机号" << "Hash" << "账号文件数" << "账号大小" << "状态");
	m_pTabs->addTab(m_pSnapTree, "本体与账号");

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

	m_pBtnSetBase = new QPushButton("设为原始镜像", this);
	m_pBtnSetBase->setToolTip("把选中的快照定为「纯净本体」基线。切换账号时先重置到这里，再叠加账号包。\n"
		"软件本体升级或重装之后需要重设一次。");
	connect(m_pBtnSetBase, &QPushButton::clicked, this, &CAccountManagerWindow::OnSetBaseSnapshot);
	pSnapRow->addWidget(m_pBtnSetBase);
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

	// 快照 / 登录态 / 纯净状态：这三个动作作用在「本体与账号」页，与账号包无关。
	QHBoxLayout* pRow3 = new QHBoxLayout();
	m_pBtnDelSnap = new QPushButton("删除快照", this);
	connect(m_pBtnDelSnap, &QPushButton::clicked, this, &CAccountManagerWindow::OnDeleteSnapshot);
	pRow3->addWidget(m_pBtnDelSnap);

	m_pBtnLogout = new QPushButton("清除登录状态", this);
	m_pBtnLogout->setToolTip("只删除账号文件与账号指针，工具、缓存、升级结果都保留（秒级）。\n"
		"清完之后箱体仍是「日常状态」，只是没有登录。");
	connect(m_pBtnLogout, &QPushButton::clicked, this, &CAccountManagerWindow::OnClearLogin);
	pRow3->addWidget(m_pBtnLogout);

	m_pBtnPurity = new QPushButton("纯净状态", this);
	m_pBtnPurity->setToolTip("纯净状态 = 原始镜像的内容 + 实时文件清单，不额外备份任何内容。\n"
		"「还原纯净」：丢掉拍完快照后新写的那一层，指针切回原始镜像（秒级、零拷贝）。\n"
		"「更新纯净」：把当前改动拍成新快照并设为基线（移动语义，几秒，不额外占空间；"
		"旧基线作为父层保留，删除会丢文件）。");
	connect(m_pBtnPurity, &QPushButton::clicked, this, &CAccountManagerWindow::OnPurityState);
	pRow3->addWidget(m_pBtnPurity);
	pRow3->addStretch(1);

	// 设置：切换账号前是否把当前登录态备份成 auto-backup 包。
	// 勾选 = 每次切号前留一份后悔药；不勾选 = 切号不再产生备份包。
	m_pAutoBackup = new QCheckBox("切换账号前自动备份当前账号", this);
	m_pAutoBackup->setChecked(true);
	m_pAutoBackup->setToolTip("勾选：切号前把箱内当前账号备份成 auto-backup 包（可回滚到切换前）。\n"
		"不勾选：切号直接重置到原始镜像再叠加目标包，不再产生备份包。\n"
		"该设置保存在账号库 settings.json，命令行 loginbox 也遵循它。");
	connect(m_pAutoBackup, &QCheckBox::toggled, this, &CAccountManagerWindow::OnAutoBackupToggled);
	pRow2->addWidget(m_pAutoBackup);
	pRow2->addStretch(1);

	connect(m_pSnapTree, &QTreeWidget::itemSelectionChanged, this, &CAccountManagerWindow::UpdateButtons);
	connect(m_pPackageTree, &QTreeWidget::itemSelectionChanged, this, &CAccountManagerWindow::UpdateButtons);
	connect(m_pTabs, &QTabWidget::currentChanged, this, &CAccountManagerWindow::UpdateButtons);

	m_pStatus = new QLabel("就绪", this);
	m_pStatus->setWordWrap(true);

	// 账号恢复会「重置到原始镜像 + 叠加账号包」，耗时以分钟计，必须有可见进度。
	m_pProgress = new QProgressBar(this);
	m_pProgress->setRange(0, 100);
	m_pProgress->setValue(0);
	m_pProgress->setVisible(false);

	QVBoxLayout* pMain = new QVBoxLayout(this);
	pMain->addWidget(pTop);
	pMain->addWidget(m_pTabs, 1);
	pMain->addLayout(pSnapRow);
	pMain->addLayout(pRow1);
	pMain->addLayout(pRow2);
	pMain->addLayout(pRow3);
	pMain->addWidget(m_pProgress);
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
	UpdateButtons();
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

	SetStatus("正在读取本体、运行态与账号…");
	QJsonObject Result = ExecCommand(QStringList() << "account" << "snapshots" << Box);
	if (Result.isEmpty())
		return;

	m_Snapshots = Result["snapshots"].toArray();
	m_LiveId = Result["current"].toString();
	// 设置项与快照一起下发：回填「自动备份」勾选（不触发写回）。
	QJsonObject SettingsObj = Result["settings"].toObject();
	if (SettingsObj.contains("autoBackupBeforeRestore")) {
		m_bLoadingSettings = true;
		m_pAutoBackup->setChecked(SettingsObj["autoBackupBeforeRestore"].toBool(true));
		m_bLoadingSettings = false;
	}
	QJsonObject Base = Result["base"].toObject();
	QJsonObject BaseInfo = Result["baseInfo"].toObject();
	m_BaseId = Base["id"].toString();

	QString BaseName = Base["name"].toString();
	if (BaseName.isEmpty())
		BaseName = QString("未命名");
	QJsonArray Accs = Result["accounts"].toArray();
	QJsonArray Runtime = Result["runtimeAccounts"].toArray();
	QJsonArray Snaps = Result["snapshots"].toArray();

	QFont BoldFont = m_pSnapTree->font();
	BoldFont.setBold(true);

	// ── 第一层：本体（原始镜像）─────────────────────────────────────────
	// 这是「重置基线」：切换账号时先把箱体退回这里，再叠加账号包。
	// 软件本体可以随便升级/重装，只要重新拍一张快照并「设为原始镜像」即可。
	QTreeWidgetItem* pBaseItem = new QTreeWidgetItem(m_pSnapTree);
	if (m_BaseId.isEmpty()) {
		pBaseItem->setText(0, "本体（原始镜像）：尚未设定");
		pBaseItem->setText(6, "无快照");
	} else {
		QString BaseLabel = QString("本体（原始镜像）：快照 %1 · %2").arg(m_BaseId, BaseName);
		if (Base["isCurrent"].toBool())
			BaseLabel += "　[当前]";
		pBaseItem->setText(0, BaseLabel);
		pBaseItem->setText(6, BaseInfo["explicit"].toBool() ? "已显式设定" : "按规则推断");
	}
	pBaseItem->setFont(0, BoldFont);
	pBaseItem->setData(0, Qt::UserRole, "base");

	// ── 第二层：运行态（当前箱 = 本体 + 账号包 + 临时改动）──────────────
	QTreeWidgetItem* pRuntimeItem = new QTreeWidgetItem(m_pSnapTree);
	QJsonObject Upper = Result["writableLayer"].toObject();
	qint64 UpperFiles = Upper["files"].toVariant().toLongLong();
	qint64 UpperBytes = Upper["bytes"].toVariant().toLongLong();
	QString UpperNote = QString("写入层 %1 个文件 / %2").arg(UpperFiles).arg(FormatSize64(UpperBytes));
	QString RuntimeLabel;
	if (Runtime.isEmpty()) {
		RuntimeLabel = QString("运行态：未登录（%1；还原纯净会整体丢弃）").arg(UpperNote);
		pRuntimeItem->setText(6, "无账号");
	} else {
		QStringList Names;
		for (int i = 0; i < Runtime.size(); ++i) {
			QJsonObject Acc = Runtime[i].toObject();
			Names << QString("%1（%2）").arg(Acc["displayName"].toString(), Acc["hash"].toString().left(8));
		}
		RuntimeLabel = QString("运行态：已登录 %1（%2）").arg(Names.join("、"), UpperNote);
		pRuntimeItem->setText(1, Runtime[0].toObject()["displayName"].toString());
		pRuntimeItem->setText(2, Runtime[0].toObject()["phone"].toString());
		pRuntimeItem->setText(3, Runtime[0].toObject()["hash"].toString().left(8));
		pRuntimeItem->setText(4, QString::number(Runtime[0].toObject()["files"].toVariant().toLongLong()));
		pRuntimeItem->setText(5, FormatSize64(Runtime[0].toObject()["bytes"].toVariant().toLongLong()));
		pRuntimeItem->setText(6, "当前登录");
	}
	pRuntimeItem->setText(0, "  └ " + RuntimeLabel);
	pRuntimeItem->setData(0, Qt::UserRole, "runtime");

	// ── 第三层：账号（从各快照差分提取出来的登录态，按 hash 去重）────────
	// 它们和快照生命周期解耦：包留下来了，快照删掉也不影响。
	QTreeWidgetItem* pAccRoot = new QTreeWidgetItem(m_pSnapTree);
	pAccRoot->setText(0, QString("账号（%1 个，来自快照差分）").arg(Accs.size()));
	pAccRoot->setFont(0, BoldFont);
	pAccRoot->setData(0, Qt::UserRole, "accounts");
	for (int i = 0; i < Accs.size(); ++i) {
		QJsonObject Acc = Accs[i].toObject();
		QString SourceId = Acc["sourceSnapshot"].toString();
		QString SourceName = Acc["sourceSnapshotName"].toString();

		QTreeWidgetItem* pItem = new QTreeWidgetItem(pAccRoot);
		pItem->setText(0, QString("├ 来源 %1").arg(SourceId.isEmpty() ? "运行态" : QString("快照 %1").arg(SourceId)));
		pItem->setText(1, Acc["displayName"].toString());
		pItem->setText(2, Acc["phone"].toString());
		pItem->setText(3, Acc["hash"].toString().left(8));
		pItem->setText(4, QString::number(Acc["files"].toVariant().toLongLong()));
		pItem->setText(5, FormatSize64(Acc["bytes"].toVariant().toLongLong()));
		QString State = Acc["inUse"].toBool() ? "在用" : "已提取";
		if (!SourceName.isEmpty())
			State += QString(" · %1").arg(SourceName);
		pItem->setText(6, State);
		// UserRole 存 hash，UserRole+1 存来源快照 id（兼容“保存选中快照账号为包”）
		pItem->setData(0, Qt::UserRole, Acc["hash"].toString());
		pItem->setData(0, Qt::UserRole + 1, SourceId);
	}
	pAccRoot->setExpanded(true);

	// ── 第四层：快照（原料，提完账号包就能删）───────────────────────────
	QTreeWidgetItem* pSnapRoot = new QTreeWidgetItem(m_pSnapTree);
	pSnapRoot->setText(0, QString("快照（%1 个，提取账号包后即可删除）").arg(Snaps.size()));
	pSnapRoot->setFont(0, BoldFont);
	pSnapRoot->setData(0, Qt::UserRole, "snapshots");
	for (int i = 0; i < Snaps.size(); ++i) {
		QJsonObject Snap = Snaps[i].toObject();
		QString Id = Snap["id"].toString();
		QString Label = QString("快照 %1 · %2").arg(Id, Snap["name"].toString());
		QStringList Marks;
		if (Snap["isBase"].toBool())
			Marks << "原始镜像";
		if (Snap["isCurrent"].toBool())
			Marks << "当前";
		// 列 4/5 = 该快照链里的账号文件；本层自己的增量放状态列，
		// 否则增量层只有几十个文件时会让人误以为「快照里没内容」。
		qint64 LayerFiles = Snap["files"].toVariant().toLongLong();
		qint64 LayerBytes = Snap["bytes"].toVariant().toLongLong();
		qint64 AccFiles = Snap["accountFiles"].toVariant().toLongLong();
		Marks << QString("本层 %1 个文件 / %2").arg(LayerFiles).arg(FormatSize64(LayerBytes));
		QTreeWidgetItem* pItem = new QTreeWidgetItem(pSnapRoot);
		pItem->setText(0, "├ " + Label);
		pItem->setText(4, AccFiles > 0 ? QString::number(AccFiles) : QString("—"));
		pItem->setText(5, AccFiles > 0
			? FormatSize64(Snap["accountBytes"].toVariant().toLongLong())
			: QString("—"));
		pItem->setText(6, Marks.join(" · "));
		pItem->setToolTip(4, "该快照链（含父层）里能看见的账号文件数；「—」= 这张快照里没有账号文件");
		pItem->setToolTip(6, QString("本层增量：这张快照自己存了多少文件（增量层，不含父层）"));
		if (Snap["isBase"].toBool())
			pItem->setFont(0, BoldFont);
		pItem->setData(0, Qt::UserRole, QString("snap:%1").arg(Id));
	}
	pSnapRoot->setExpanded(true);

	pBaseItem->setExpanded(true);
	m_pSnapTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("1 个本体 · %1 个账号 · %2 个快照").arg(Accs.size()).arg(Snaps.size()));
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

QString CAccountManagerWindow::SelectedSnapshotRow()
{
	QTreeWidgetItem* pItem = m_pSnapTree->currentItem();
	if (!pItem)
		return QString();
	QString Role = pItem->data(0, Qt::UserRole).toString();
	if (Role.startsWith("snap:"))
		return Role.mid(5);
	// 账号行：来源快照 id 就是它的归属快照
	QString Source = pItem->data(0, Qt::UserRole + 1).toString();
	return Source;
}

void CAccountManagerWindow::SetBusy(bool bBusy)
{
	m_bBusy = bBusy;
	m_pProgress->setVisible(bBusy);
	if (bBusy)
		m_pProgress->setValue(0);
	m_pTabs->setEnabled(!bBusy);
	m_pBtnSwitch->setEnabled(!bBusy);
	m_pBtnSave->setEnabled(!bBusy);
	m_pBtnSaveSnap->setEnabled(!bBusy);
	m_pBtnExport->setEnabled(!bBusy);
	m_pBtnImport->setEnabled(!bBusy);
	m_pBtnDelete->setEnabled(!bBusy);
	m_pBtnCompare->setEnabled(!bBusy);
	m_pBtnSetBase->setEnabled(!bBusy);
	m_pBtnPrepare->setEnabled(!bBusy);
	m_pBtnFinish->setEnabled(!bBusy);
	m_pAutoBackup->setEnabled(!bBusy);
	m_pBtnDelSnap->setEnabled(!bBusy);
	m_pBtnLogout->setEnabled(!bBusy);
	m_pBtnPurity->setEnabled(!bBusy);
	UpdateButtons();
}

void CAccountManagerWindow::OnBridgeProgress(int Percent, const QString& Message)
{
	if (!m_bBusy)
		return;
	m_pProgress->setValue(qBound(0, Percent, 100));
	SetStatus(QString("%1%（%2）").arg(Percent).arg(Message));
}

void CAccountManagerWindow::OnBridgeFinished(const QJsonObject& Result)
{
	disconnect(m_ConnFinished);
	disconnect(m_ConnFailed);
	disconnect(m_ConnProgress);
	SetBusy(false);

	QString Op = m_PendingOp;
	m_PendingOp.clear();

	QString Text;
	if (Op == "purity-apply") {
		// 还原 = 丢整层写入层 + 指针切回基线。真实的丢弃量是 upperFiles/upperBytes：
		// 「deleted」只数基线里没有的那些，改动过的文件也一起丢，不能拿它当总量。
		qint64 UpperFiles = Result["upperFiles"].toVariant().toLongLong();
		qint64 UpperBytes = Result["upperBytes"].toVariant().toLongLong();
		Text = QString("已还原到纯净状态（快照 %1）：丢弃写入层 %2 个文件（%3，其中 %4 个是基线里没有的），切回原始镜像。")
			.arg(Result["base"].toString())
			.arg(UpperFiles)
			.arg(FormatSize64(UpperBytes))
			.arg(Result["deleted"].toInt());
		if (Result["logout"].toObject()["deleted"].toInt() > 0)
			Text += "\n已清除登录状态。";
	} else if (Op == "purity-capture") {
		QJsonObject Snap = Result["snapshot"].toObject();
		qint64 ViewFiles = Snap["files"].toVariant().toLongLong();
		if (Result.contains("viewFiles"))
			ViewFiles = Result["viewFiles"].toVariant().toLongLong();
		Text = QString("已把当前箱体记录为新的纯净状态（快照 %1，含 %2 个文件；本次只新增了这一层 %3 个文件）。")
			.arg(Snap["id"].toString())
			.arg(ViewFiles)
			.arg(Snap["files"].toVariant().toLongLong());
	} else if (Op == "logout") {
		QString Mode = Result["mode"].toString();
		if (Mode == "reset") {
			Text = QString("账号文件存放在快照层里（只读原料），单个文件删不掉："
				"已把整个箱体切回原始镜像，写入层的临时改动一并丢弃。");
			if (Result["deleted"].toInt() > 0)
				Text += QString("涉及 %1 个账号文件。").arg(Result["deleted"].toInt());
		} else {
			Text = QString("已清除登录状态：删除 %1 个账号文件。").arg(Result["deleted"].toInt());
		}
		if (Result["pointerRemoved"].toBool())
			Text += "账号指针已移除。";
	} else {
		QString Name = Result["restored"].toObject()["name"].toString();
		if (Name.isEmpty())
			Name = Result["restored"].toObject()["file"].toString();
		int Verified = Result["verifiedFiles"].toInt();
		int PackageFiles = Result["packageFiles"].toInt();
		QString ResetFrom = Result["resetFrom"].toString();
		if (ResetFrom.isEmpty()) {
			Text = QString("账号包“%1”已叠加到当前箱体（未重置本体）。").arg(Name);
		} else {
			Text = QString("已重置到原始镜像（快照 %1），并叠加账号包“%2”。").arg(ResetFrom, Name);
		}
		Text += QString("校验通过 %1/%2 个文件。").arg(Verified).arg(PackageFiles);
	}

	QJsonArray Warnings = Result["warnings"].toArray();
	if (!Warnings.isEmpty()) {
		QStringList Lines;
		for (int i = 0; i < Warnings.size(); ++i)
			Lines << Warnings[i].toString();
		Text += QString(" 提示：%1").arg(Lines.join("；"));
	}
	// 先刷新（内部会改写状态栏），再把结论放回去。
	OnRefresh();
	SetStatus(Text);
}

void CAccountManagerWindow::OnBridgeFailed(const QString& Error)
{
	disconnect(m_ConnFinished);
	disconnect(m_ConnFailed);
	disconnect(m_ConnProgress);
	SetBusy(false);
	SetStatus(QString("切换失败：%1").arg(Error), true);
	OnRefresh();
}

void CAccountManagerWindow::OnSetBaseSnapshot()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法设置原始镜像。", true);
		return;
	}
	QString SnapId = SelectedSnapshotRow();
	if (SnapId.isEmpty()) {
		SetStatus("请先在下面“快照”分组里选择一个快照。", true);
		return;
	}
	if (QMessageBox::question(this, "设为原始镜像",
		QString("把快照 %1 定为「原始镜像」后，每次切换账号都会先把箱体重置到它，再叠加账号包。\n"
			"它应当是一个未登录的纯净本体（软件已装好、没有账号）。是否继续？").arg(SnapId),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	QJsonObject Result = ExecCommand(QStringList() << "account" << "base" << Box << SnapId);
	if (Result.isEmpty())
		return;
	QJsonArray Warnings = Result["warnings"].toArray();
	QString Text = QString("快照 %1 已设为原始镜像。").arg(SnapId);
	if (!Warnings.isEmpty())
		Text += QString(" 注意：%1").arg(Warnings[0].toString());
	SetStatus(Text);
	LoadSnapshots();
}

// 设置项：切换账号前是否自动备份当前账号。
// 状态存在账号库 settings.json（CLI 与 GUI 同源），这里只负责写回与回滚显示。
void CAccountManagerWindow::OnAutoBackupToggled(bool bChecked)
{
	if (m_bLoadingSettings || m_bBusy)
		return;
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法保存设置。", true);
		return;
	}

	QJsonObject Result = ExecCommand(QStringList()
		<< "account" << "settings" << Box
		<< "--auto-backup" << (bChecked ? "on" : "off"));
	if (Result.isEmpty()) {
		// 写失败：把勾选恢复成实际状态，别让界面骗人。
		m_bLoadingSettings = true;
		m_pAutoBackup->setChecked(!bChecked);
		m_bLoadingSettings = false;
		return;
	}

	SetStatus(bChecked
		? "已开启：每次切换账号前会把当前登录态备份成 auto-backup 包。"
		: "已关闭：切换账号不再自动备份当前登录态（只保留原始镜像 + 目标账号包）。");
}

// 删除快照：原始镜像那张不允许删（它是纯净状态的唯一内容来源）。
void CAccountManagerWindow::OnDeleteSnapshot()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法删除快照。", true);
		return;
	}
	QTreeWidgetItem* pCur = m_pSnapTree->currentItem();
	if (!pCur || !pCur->data(0, Qt::UserRole).toString().startsWith("snap:")) {
		SetStatus("请先在下面「快照」分组里选择一张快照（账号行不能当删除目标）。", true);
		return;
	}
	QString SnapId = SelectedSnapshotRow();
	if (SnapId == m_BaseId) {
		QMessageBox::warning(this, "LoginBox",
			QString("快照 %1 是「原始镜像」，纯净状态的内容就存在它里面，不能删除。\n\n"
				"如果你已经升级完、想把当前状态作为新的起点，请先用「纯净状态 → 更新纯净」；"
				"旧基线会作为新快照的父层保留（删它会丢失只存在于它里面的文件）。").arg(SnapId));
		return;
	}

	if (QMessageBox::question(this, "LoginBox",
		QString("删除快照 %1 及其快照目录？该快照占用的空间会被释放，删除后不可恢复。\n\n"
			"注意：当前生效快照链上的每一层（包括「当前」这张本身）都不能删——删了箱内会立刻缺文件，"
			"后端会直接拒绝。请先删链尾/不在链上的快照。").arg(SnapId),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	SetStatus(QString("正在删除快照 %1…").arg(SnapId));
	QJsonObject Result = ExecCommand(QStringList() << "snap-delete" << Box << SnapId);
	if (Result.isEmpty())
		return;
	OnRefresh();
	QString Done = QString("快照 %1 已删除，空间已释放。").arg(SnapId);
	// snap-delete 的返回是 {box,deleted,merged}：merged>0 表示动手前把子层并了进来，
	// 这会让_delete内容变化_，必须告诉用户，不然他会以为"删了就没事"。
	if (Result["merged"].toBool())
		Done += " 注意：本次带了 --merge，删除前已把子快照并进来，箱内内容按合并后的状态生效。";
	SetStatus(Done);
}

// 清除登录状态：只删账号文件 + 指针 + 记账，工具/缓存/升级一律不动。
void CAccountManagerWindow::OnClearLogin()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法清除登录状态。", true);
		return;
	}
	if (QMessageBox::question(this, "清除登录状态",
		"只会删除账号文件与账号指针，安装过的工具、缓存和升级结果都保留。\n"
		"清完之后箱体仍是「日常状态」，只是没有登录。是否继续？",
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	RunBridge(QStringList() << "account" << "logout" << Box << "--wait-ms" << "15000",
		QString(), "logout", "正在清除登录状态…");
}

// 纯净状态：先只读对比，再把「还原 / 更新」交给用户决定。
void CAccountManagerWindow::OnPurityState()
{
	QString Box = CurrentBoxName();
	if (Box.isEmpty()) {
		SetStatus("未指定隔离箱，无法使用纯净状态。", true);
		return;
	}
	if (m_BaseId.isEmpty()) {
		SetStatus("还没有「原始镜像」，请先拍一张未登录的干净快照并设为原始镜像。", true);
		return;
	}

	SetStatus("正在对比当前箱体与原始镜像（只读，不改任何文件）…");
	QJsonObject St = ExecCommand(QStringList() << "account" << "purity" << Box);
	if (St.isEmpty())
		return;

	QJsonObject Base = St["base"].toObject();
	qint64 AddedBytes = St["addedBytes"].toVariant().toLongLong();
	QString BaseLabel = QString("快照 %1 · %2").arg(Base["id"].toString(), Base["name"].toString());
	QString Logged = St["loggedIn"].toBool() ? "已登录（还原后会被清除）" : "未登录";

	QMessageBox Dlg(this);
	Dlg.setWindowTitle("纯净状态");
	Dlg.setIcon(QMessageBox::Question);
	Dlg.setText(QString("<b>纯净状态基线：</b>%1<br>"
		"当前登录：%2<br><br>"
		"当前箱体相对纯净状态：<br>"
		"· 多出 <b>%3</b> 个文件（%4） <span style='color:gray'>还原时丢弃</span><br>"
		"· 改动 <b>%5</b> 个 <span style='color:gray'>随写入层一起丢弃，回到基线内容</span><br>"
		"· 缺失 <b>%6</b> 个 <span style='color:gray'>切回基线后自动回来</span><br><br>"
		"<b>还原纯净</b>：丢掉拍完快照后新写的那一层，指针切回原始镜像 —— 秒级、零拷贝。<br>"
		"<b>更新纯净</b>：把当前改动拍成新快照并设为基线 —— 移动语义，几秒完成，不额外占空间；"
		"旧基线作为父层保留（删它才会丢文件）。")
		.arg(BaseLabel, Logged)
		.arg(St["added"].toInt())
		.arg(FormatSize64(AddedBytes))
		.arg(St["changed"].toInt())
		.arg(St["removed"].toInt()));

	QPushButton* pApplyBtn = Dlg.addButton("还原纯净", QMessageBox::AcceptRole);
	QPushButton* pCaptureBtn = Dlg.addButton("更新纯净", QMessageBox::ActionRole);
	Dlg.addButton("取消", QMessageBox::RejectRole);
	Dlg.exec();

	if (!Dlg.clickedButton() || Dlg.clickedButton()->text() == "取消") {
		// 别把"正在对比…"留在状态栏上，看起来像还在跑。
		SetStatus(QString("已取消。当前箱体 %1 个文件，与原始镜像一致：%2。")
			.arg(St["liveFiles"].toVariant().toLongLong())
			.arg(St["added"].toInt() == 0 && St["changed"].toInt() == 0 && St["removed"].toInt() == 0
				? "是" : "否"));
		return;
	}

	if (Dlg.clickedButton() == pApplyBtn) {
		QString Warn = St["loggedIn"].toBool()
			? "\n\n注意：还原后会保持「未登录」，当前登录态会被清除（账号包还在，随时可切回）。"
			: "";
		if (QMessageBox::question(this, "还原纯净状态",
			QString("会丢掉拍完快照后新写的那一层（%1 个文件，%2），指针切回原始镜像快照 %3。%4\n\n"
				"几秒完成，账号包不受影响，随时可切回。是否继续？")
				.arg(St["added"].toInt())
				.arg(FormatSize64(AddedBytes))
				.arg(m_BaseId)
				.arg(Warn),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
			return;
		RunBridge(QStringList() << "account" << "purity" << Box << "--apply" << "--wait-ms" << "15000",
			QString(), "purity-apply", "正在还原到纯净状态…");
		return;
	}

	if (Dlg.clickedButton() == pCaptureBtn) {
		if (QMessageBox::question(this, "更新纯净状态",
			QString("会把当前箱体（含当前登录态、已装的工具）拍成新快照并设为新的纯净状态。\n"
				"· 只把「拍完上次快照后新写的那一层」移进新快照，几秒完成、不额外占空间；\n"
				"· 旧基线（快照 %1）会保留为父层，不会删除（删它会丢失只存在于它里面的文件）。\n\n"
				"之后「还原纯净」就会回到这一刻的样子。是否继续？").arg(m_BaseId),
			QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
			return;
		RunBridge(QStringList() << "account" << "purity" << Box << "--capture" << "--name" << "纯净状态"
			<< "--wait-ms" << "15000",
			QString(), "purity-capture", "正在把当前箱体记录为纯净状态…");
	}
}

void CAccountManagerWindow::RunSwitchPackage(const QString& Package, const QString& Password)
{
	QString Box = CurrentBoxName();
	RunBridge(QStringList()
		<< "account" << "restore" << Box << Package << "--wait-ms" << "15000",
		Password, "restore",
		QString("正在切换到账号包“%1”：停箱 → 重置本体 → 叠加账号…").arg(Package));
}

// 统一的异步执行入口：purity / logout / restore 都走这条，进度条与错误处理一致。
void CAccountManagerWindow::RunBridge(const QStringList& Args, const QString& Password,
	const QString& Op, const QString& BusyText)
{
	if (m_bBusy)
		return;
	m_PendingOp = Op;
	SetBusy(true);
	m_pProgress->setValue(0);
	SetStatus(BusyText);

	m_ConnFinished = connect(m_pBridge, &CAccountBridge::Finished, this, &CAccountManagerWindow::OnBridgeFinished);
	m_ConnFailed = connect(m_pBridge, &CAccountBridge::Failed, this, &CAccountManagerWindow::OnBridgeFailed);
	m_ConnProgress = connect(m_pBridge, &CAccountBridge::Progress, this, &CAccountManagerWindow::OnBridgeProgress);

	m_pBridge->RunWithProgress(Args, Password);
}

// 按钮可用性：账号包三个动作只在「账号包」页生效；快照删除遵循原始镜像保护。
void CAccountManagerWindow::UpdateButtons()
{
	bool bBusy = m_bBusy;
	bool bPkgTab = m_pTabs->currentWidget() == m_pPackageTree;
	bool bHasPkg = !SelectedPackageName().isEmpty();

	// 「删除此包」「切换」「导出」作用对象是账号包，绝不能在本体页对快照行生效。
	m_pBtnDelete->setEnabled(!bBusy && bPkgTab && bHasPkg);
	m_pBtnSwitch->setEnabled(!bBusy && bPkgTab && bHasPkg);
	m_pBtnExport->setEnabled(!bBusy && bPkgTab && bHasPkg);
	m_pBtnDelete->setToolTip(bPkgTab ? "删除选中的账号包（先备份到 _deleted_packages）"
		: "只在「账号包」页可用；本页的「删除快照」请用下面那个按钮。");

	// 只有真正的「快照」行才算快照；账号行只是记录了来源快照，不能当删除目标。
	QTreeWidgetItem* pCur = m_pSnapTree->currentItem();
	bool bSnapRow = pCur && pCur->data(0, Qt::UserRole).toString().startsWith("snap:");
	QString SnapId = bSnapRow ? SelectedSnapshotRow() : QString();
	bool bIsBase = !SnapId.isEmpty() && SnapId == m_BaseId;
	m_pBtnDelSnap->setEnabled(!bBusy && !SnapId.isEmpty() && !bIsBase);
	m_pBtnDelSnap->setToolTip(bIsBase
		? QString("快照 %1 是原始镜像——纯净状态的唯一内容来源，不能删除。\n"
			"先「更新纯净状态」，或把别的快照设为原始镜像。").arg(SnapId)
		: "删除选中的快照（在下面「快照」分组里选一张）。");

	m_pBtnLogout->setEnabled(!bBusy);
	m_pBtnPurity->setEnabled(!bBusy && !m_BaseId.isEmpty());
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
	if (Hash.isEmpty() || Hash.startsWith("snap:")) {
		SetStatus("请选择账号行（而不是快照/分组标题行）。", true);
		return;
	}

	// 来源是运行态（没有快照 id）时，从箱根读，后端会先停箱保证不读到撕裂的文件。
	bool bLive = SnapshotId.isEmpty();
	bool bOk = false;
	QString Password = QInputDialog::getText(this, "保存账号为包",
		bLive
			? QString("将运行态中的账号 %1 保存为账号包（会先停止隔离箱），密码（可选，留空则明文包）：")
				.arg(pItem->text(1))
			: QString("将快照 %1 中的账号 %2 保存为账号包（无需切换快照、无需停止隔离箱），密码（可选，留空则明文包）：")
				.arg(SnapshotId).arg(pItem->text(1)),
		QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	QStringList Args;
	Args << "account" << "save" << Box << Hash;
	if (!bLive)
		Args << "--snapshot" << SnapshotId;

	SetStatus(bLive ? "正在从运行态保存账号为包..." : "正在从快照保存账号为包...");
	QJsonObject Result = ExecCommand(Args, Password);
	if (Result.isEmpty())
		return;

	SetStatus(bLive
		? QString("运行态账号 %1 已保存为账号包。").arg(Hash.left(8))
		: QString("快照 %1 的账号 %2 已保存为账号包。").arg(SnapshotId).arg(Hash.left(8)));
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

	QString BackupStep = m_pAutoBackup->isChecked()
		? "2. 自动备份箱内当前登录态为 auto-backup 包；\n"
		: "2. 不备份当前登录态（设置里已关闭自动备份）；\n";
	if (QMessageBox::question(this, "LoginBox",
		QString("切换到账号包“%1”会：\n\n"
			"1. 停止该隔离箱中的所有进程；\n"
			"%2"
			"3. 把箱体重置到「原始镜像」（干净本体，当前的临时改动会丢失）；\n"
			"4. 叠加该账号包并逐文件校验。\n\n是否继续？").arg(Name, BackupStep),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	bool bOk = false;
	QString Password = QInputDialog::getText(this, "切换账号",
		"密码（可选，留空则明文包）：", QLineEdit::Password, QString(), &bOk);
	if (!bOk)
		return;

	RunSwitchPackage(Name, Password);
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
