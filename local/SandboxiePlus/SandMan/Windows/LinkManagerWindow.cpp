#include "stdafx.h"
#include "LinkManagerWindow.h"
#include "AccountBridge.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

static bool LinkJsonBool(const QJsonValue& Value)
{
	if (Value.isBool())
		return Value.toBool();
	const QString Text = Value.toString().trimmed().toLower();
	return Text == "true" || Text == "1" || Text == "yes" || Text == "ok";
}

CLinkManagerWindow::CLinkManagerWindow(const QString& BoxName, QWidget* parent)
	: QDialog(parent)
{
	m_BoxName = BoxName;
	m_pBridge = new CAccountBridge(this);

	setWindowTitle(m_BoxName.isEmpty() ? "LoginBox - 共享卷与服务"
		: QString("LoginBox - 共享卷与服务 (%1)").arg(m_BoxName));

	BuildLayout();
	resize(860, 560);
	OnRefresh();
}

CLinkManagerWindow::~CLinkManagerWindow()
{
}

void CLinkManagerWindow::ShowLinkManager(const QString& BoxName, QWidget* parent)
{
	CLinkManagerWindow Window(BoxName, parent);
	Window.exec();
}

void CLinkManagerWindow::BuildLayout()
{
	QWidget* pTop = new QWidget(this);
	QHBoxLayout* pTopLayout = new QHBoxLayout(pTop);
	pTopLayout->setContentsMargins(0, 0, 0, 0);
	pTopLayout->addWidget(new QLabel("当前隔离箱：", pTop));
	pTopLayout->addWidget(new QLabel(m_BoxName.isEmpty() ? "（未指定）" : m_BoxName, pTop));
	pTopLayout->addSpacing(16);
	m_pDataRoot = new QLabel("数据目录：", pTop);
	pTopLayout->addWidget(m_pDataRoot, 1);
	QPushButton* pRefresh = new QPushButton("刷新", pTop);
	connect(pRefresh, &QPushButton::clicked, this, &CLinkManagerWindow::OnRefresh);
	pTopLayout->addWidget(pRefresh);

	m_pTabs = new QTabWidget(this);

	// ---- 共享卷 ----
	QWidget* pVolumePage = new QWidget(m_pTabs);
	QVBoxLayout* pVolumeLayout = new QVBoxLayout(pVolumePage);
	m_pVolumeTree = new QTreeWidget(pVolumePage);
	m_pVolumeTree->setRootIsDecorated(false);
	m_pVolumeTree->setAlternatingRowColors(true);
	m_pVolumeTree->setHeaderLabels(QStringList() << "卷名" << "路径" << "成员隔离箱" << "是否存在");
	pVolumeLayout->addWidget(m_pVolumeTree);

	QHBoxLayout* pVolumeButtons = new QHBoxLayout();
	QPushButton* pBtnCreateVol = new QPushButton("新建卷", pVolumePage);
	connect(pBtnCreateVol, &QPushButton::clicked, this, &CLinkManagerWindow::OnVolumeCreate);
	pVolumeButtons->addWidget(pBtnCreateVol);
	QPushButton* pBtnAttach = new QPushButton("加入成员", pVolumePage);
	connect(pBtnAttach, &QPushButton::clicked, this, &CLinkManagerWindow::OnVolumeAttach);
	pVolumeButtons->addWidget(pBtnAttach);
	QPushButton* pBtnDetach = new QPushButton("移除成员", pVolumePage);
	connect(pBtnDetach, &QPushButton::clicked, this, &CLinkManagerWindow::OnVolumeDetach);
	pVolumeButtons->addWidget(pBtnDetach);
	QPushButton* pBtnRemoveVol = new QPushButton("删除卷", pVolumePage);
	connect(pBtnRemoveVol, &QPushButton::clicked, this, &CLinkManagerWindow::OnVolumeRemove);
	pVolumeButtons->addWidget(pBtnRemoveVol);
	pVolumeButtons->addStretch(1);
	pVolumeLayout->addLayout(pVolumeButtons);
	m_pTabs->addTab(pVolumePage, "共享卷");

	// ---- 服务发现 ----
	QWidget* pLinkPage = new QWidget(m_pTabs);
	QVBoxLayout* pLinkLayout = new QVBoxLayout(pLinkPage);
	m_pLinkTree = new QTreeWidget(pLinkPage);
	m_pLinkTree->setRootIsDecorated(false);
	m_pLinkTree->setAlternatingRowColors(true);
	m_pLinkTree->setHeaderLabels(QStringList() << "名称" << "隔离箱" << "地址" << "可达");
	pLinkLayout->addWidget(m_pLinkTree);

	QHBoxLayout* pLinkButtons = new QHBoxLayout();
	QPushButton* pBtnCreateLink = new QPushButton("新建服务", pLinkPage);
	connect(pBtnCreateLink, &QPushButton::clicked, this, &CLinkManagerWindow::OnLinkCreate);
	pLinkButtons->addWidget(pBtnCreateLink);
	QPushButton* pBtnRemoveLink = new QPushButton("删除服务", pLinkPage);
	connect(pBtnRemoveLink, &QPushButton::clicked, this, &CLinkManagerWindow::OnLinkRemove);
	pLinkButtons->addWidget(pBtnRemoveLink);
	pLinkButtons->addStretch(1);
	pLinkLayout->addLayout(pLinkButtons);
	m_pTabs->addTab(pLinkPage, "服务发现");

	m_pStatus = new QLabel("就绪", this);
	m_pStatus->setWordWrap(true);

	QVBoxLayout* pMain = new QVBoxLayout(this);
	pMain->addWidget(pTop);
	pMain->addWidget(m_pTabs, 1);
	pMain->addWidget(m_pStatus);
}

void CLinkManagerWindow::SetStatus(const QString& Text, bool bError)
{
	m_pStatus->setStyleSheet(bError ? "color: #c00000;" : "");
	m_pStatus->setText(Text);
}

bool CLinkManagerWindow::Exec(const QStringList& Args, QJsonObject* Out, const QString& SuccessText)
{
	QString Error;
	QJsonObject Result = m_pBridge->RunJson(Args, &Error);
	if (!Error.isEmpty()) {
		SetStatus(Error, true);
		QMessageBox::warning(this, "LoginBox", Error);
		return false;
	}
	if (Out)
		*Out = Result;
	SetStatus(SuccessText.isEmpty() ? "命令执行完成。" : SuccessText);
	return true;
}

QString CLinkManagerWindow::SelectedVolume() const
{
	QTreeWidgetItem* pItem = m_pVolumeTree->currentItem();
	return pItem ? pItem->data(0, Qt::UserRole).toString() : QString();
}

QString CLinkManagerWindow::SelectedLink() const
{
	QTreeWidgetItem* pItem = m_pLinkTree->currentItem();
	return pItem ? pItem->data(0, Qt::UserRole).toString() : QString();
}

void CLinkManagerWindow::OnRefresh()
{
	LoadVolumes();
	LoadLinks();
}

void CLinkManagerWindow::LoadVolumes()
{
	m_pVolumeTree->clear();

	QJsonObject Result;
	if (!Exec(QStringList() << "volume" << "list", &Result))
		return;

	m_pDataRoot->setText(QString("数据目录：%1").arg(Result.value("dataRoot").toString()));

	QJsonArray Volumes = Result.value("volumes").toArray();
	for (int i = 0; i < Volumes.size(); ++i) {
		QJsonObject Volume = Volumes[i].toObject();
		QStringList Boxes;
		QJsonArray Members = Volume.value("boxes").toArray();
		for (int j = 0; j < Members.size(); ++j)
			Boxes.append(Members[j].toString());

		QTreeWidgetItem* pItem = new QTreeWidgetItem(m_pVolumeTree);
		pItem->setText(0, Volume.value("name").toString());
		pItem->setText(1, Volume.value("path").toString());
		pItem->setText(2, Boxes.join(", "));
		pItem->setText(3, LinkJsonBool(Volume.value("exists")) ? "是" : "否");
		pItem->setData(0, Qt::UserRole, Volume.value("name").toString());
		pItem->setData(0, Qt::UserRole + 1, Boxes.join(","));
		pItem->setToolTip(0, Volume.value("note").toString());
	}
	m_pVolumeTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("共享卷读取完成：%1 个卷。").arg(Volumes.size()));
}

void CLinkManagerWindow::LoadLinks()
{
	m_pLinkTree->clear();

	QJsonObject Result;
	if (!Exec(QStringList() << "link" << "list", &Result))
		return;

	QJsonArray Links = Result.value("links").toArray();
	for (int i = 0; i < Links.size(); ++i) {
		QJsonObject Link = Links[i].toObject();
		QTreeWidgetItem* pItem = new QTreeWidgetItem(m_pLinkTree);
		pItem->setText(0, Link.value("name").toString());
		pItem->setText(1, Link.value("box").toString());
		pItem->setText(2, Link.value("url").toString());
		pItem->setText(3, LinkJsonBool(Link.value("reachable")) ? "是" : "否");
		pItem->setData(0, Qt::UserRole, Link.value("name").toString());
		pItem->setToolTip(2, Link.value("note").toString());
	}
	m_pLinkTree->header()->resizeSections(QHeaderView::ResizeToContents);
	SetStatus(QString("服务读取完成：%1 条服务。").arg(Links.size()));
}

void CLinkManagerWindow::OnVolumeCreate()
{
	bool Ok = false;
	const QString Name = QInputDialog::getText(this, "新建共享卷", "卷名（字母/数字/_/-）：",
		QLineEdit::Normal, QString(), &Ok).trimmed();
	if (!Ok || Name.isEmpty())
		return;

	const QString Boxes = QInputDialog::getText(this, "新建共享卷", "成员隔离箱（逗号分隔）：",
		QLineEdit::Normal, m_BoxName, &Ok);
	if (!Ok)
		return;

	QStringList Members;
	foreach (const QString& Part, Boxes.split(',')) {
		const QString Box = Part.trimmed();
		if (!Box.isEmpty())
			Members.append(Box);
	}
	if (Members.isEmpty()) {
		SetStatus("请至少填写一个成员隔离箱。", true);
		return;
	}

	if (Exec(QStringList() << "volume" << "create" << Name << "--boxes" << Members.join(","),
		Q_NULLPTR, QString("共享卷「%1」已创建。").arg(Name)))
		OnRefresh();
}

void CLinkManagerWindow::OnVolumeAttach()
{
	const QString Name = SelectedVolume();
	if (Name.isEmpty()) {
		SetStatus("请先选择一个共享卷。", true);
		return;
	}

	bool Ok = false;
	const QString Box = QInputDialog::getText(this, "加入成员",
		QString("为共享卷「%1」加入隔离箱：").arg(Name), QLineEdit::Normal, m_BoxName, &Ok).trimmed();
	if (!Ok || Box.isEmpty())
		return;

	if (Exec(QStringList() << "volume" << "attach" << Name << "--box" << Box,
		Q_NULLPTR, QString("已将「%1」加入共享卷「%2」。").arg(Box).arg(Name)))
		OnRefresh();
}

void CLinkManagerWindow::OnVolumeDetach()
{
	const QString Name = SelectedVolume();
	if (Name.isEmpty()) {
		SetStatus("请先选择一个共享卷。", true);
		return;
	}

	QTreeWidgetItem* pItem = m_pVolumeTree->currentItem();
	const QString DefaultBox = pItem->data(0, Qt::UserRole + 1).toString().split(',').value(0);
	bool Ok = false;
	const QString Box = QInputDialog::getText(this, "移除成员",
		QString("从共享卷「%1」移除隔离箱：").arg(Name), QLineEdit::Normal, DefaultBox, &Ok).trimmed();
	if (!Ok || Box.isEmpty())
		return;

	if (Exec(QStringList() << "volume" << "detach" << Name << "--box" << Box,
		Q_NULLPTR, QString("已将「%1」移出共享卷「%2」。").arg(Box).arg(Name)))
		OnRefresh();
}

void CLinkManagerWindow::OnVolumeRemove()
{
	const QString Name = SelectedVolume();
	if (Name.isEmpty()) {
		SetStatus("请先选择一个共享卷。", true);
		return;
	}

	QMessageBox Msg(this);
	Msg.setWindowTitle("删除共享卷");
	Msg.setText(QString("要删除共享卷「%1」吗？\n“仅注销”保留数据目录；“删除数据”会同时清空共享卷目录。").arg(Name));
	QPushButton* pKeep = Msg.addButton("仅注销", QMessageBox::AcceptRole);
	QPushButton* pPurge = Msg.addButton("删除数据", QMessageBox::DestructiveRole);
	Msg.addButton("取消", QMessageBox::RejectRole);
	Msg.exec();

	bool bPurge = false;
	if (Msg.clickedButton() == pPurge) {
		// 二次确认：必须手工输入卷名，防止误删共享数据
		bool Ok = false;
		const QString Confirm = QInputDialog::getText(this, "二次确认",
			QString("此操作不可恢复。请输入卷名「%1」确认删除数据：").arg(Name),
			QLineEdit::Normal, QString(), &Ok).trimmed();
		if (!Ok || Confirm != Name)
			return;
		bPurge = true;
	} else if (Msg.clickedButton() != pKeep) {
		return;
	}

	QStringList Args;
	Args << "volume" << "remove" << Name;
	if (bPurge)
		Args << "--purge";

	if (Exec(Args, Q_NULLPTR, QString("共享卷「%1」已删除。").arg(Name)))
		OnRefresh();
}

void CLinkManagerWindow::OnLinkCreate()
{
	bool Ok = false;
	const QString Name = QInputDialog::getText(this, "新建服务", "服务名称：",
		QLineEdit::Normal, QString(), &Ok).trimmed();
	if (!Ok || Name.isEmpty())
		return;

	const QString Box = QInputDialog::getText(this, "新建服务", "所属隔离箱：",
		QLineEdit::Normal, m_BoxName, &Ok).trimmed();
	if (!Ok || Box.isEmpty())
		return;

	const QString Url = QInputDialog::getText(this, "新建服务", "服务地址（URL）：",
		QLineEdit::Normal, QString(), &Ok).trimmed();
	if (!Ok || Url.isEmpty())
		return;

	const QString Note = QInputDialog::getText(this, "新建服务", "备注（可留空）：",
		QLineEdit::Normal, QString(), &Ok).trimmed();
	if (!Ok)
		return;

	QStringList Args;
	Args << "link" << "create" << Name << "--box" << Box << "--url" << Url;
	if (!Note.isEmpty())
		Args << "--note" << Note;

	if (Exec(Args, Q_NULLPTR, QString("服务「%1」已创建。").arg(Name)))
		OnRefresh();
}

void CLinkManagerWindow::OnLinkRemove()
{
	const QString Name = SelectedLink();
	if (Name.isEmpty()) {
		SetStatus("请先选择一个服务。", true);
		return;
	}

	if (QMessageBox::question(this, "删除服务",
		QString("确定删除服务「%1」吗？").arg(Name),
		QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
		return;

	if (Exec(QStringList() << "link" << "remove" << Name,
		Q_NULLPTR, QString("服务「%1」已删除。").arg(Name)))
		OnRefresh();
}
