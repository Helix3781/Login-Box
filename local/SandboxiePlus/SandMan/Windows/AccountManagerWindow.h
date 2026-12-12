#pragma once

#include <QtWidgets/QDialog>
#include <QJsonArray>
#include <QJsonObject>

class CAccountBridge;
class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTabWidget;
class QTreeWidget;

struct SAccountEntry {
	QString Name;
	QString DisplayName;
	QString Phone;
	QString Hash;
	QString Version;
	QString Date;
	QString PasswordHint;
	QString File;
	qint64 Files = 0;
	qint64 Bytes = 0;
	bool InUse = false;
};

class CAccountManagerWindow : public QDialog
{
	Q_OBJECT

public:
	CAccountManagerWindow(const QString& BoxName, QWidget* parent = Q_NULLPTR);
	~CAccountManagerWindow();

	// BoxName 可为空串（此时界面上提示“自动探测”，箱内账号探测不可用）
	static void ShowAccountManager(const QString& BoxName, QWidget* parent = Q_NULLPTR);

private slots:
	void	OnRefresh();
	void	OnSaveAccount();		// 箱内账号 -> 保存为账号包
	void	OnSaveSnapshot();		// 快照内账号 -> 保存为账号包（无需切换快照）
	void	OnSwitchPackage();		// 账号包 -> 恢复到当前箱
	void	OnExportPackage();		// 账号包 -> 导出文件
	void	OnImportPackage();		// 导入账号包文件
	void	OnDeletePackage();		// 删除账号包（在用包拒绝，删除前后端自动备份）
	void	OnUpgradePrepare();		// 升级准备
	void	OnUpgradeFinish();		// 升级核对
	void	OnCompareSnapshots();	// 比较：选两个快照，调 account diff 展示差异文件与账号
	void	OnBindAccount();		// 绑定：从比较结果选账号，调 account bind
	void	OnExtractAccount();		// 提取：调 account extract 生成账号信息文件
	void	OnSetBaseSnapshot();	// 把选中快照设为原始镜像（纯净本体基线）
	void	OnDeleteSnapshot();	// 删除选中快照（原始镜像禁止删除）
	void	OnClearLogin();		// 清除登录状态：只删账号文件+指针，工具/缓存保留
	void	OnPurityState();	// 纯净状态：对比当前箱体与原始镜像，选还原/更新
	void	UpdateButtons();	// 按页签与选中行决定按钮可用性
	void	OnAutoBackupToggled(bool bChecked);	// 设置：切换账号前是否自动备份
	void	OnBridgeProgress(int Percent, const QString& Message);
	void	OnBridgeFinished(const QJsonObject& Result);
	void	OnBridgeFailed(const QString& Error);

private:
	void	BuildLayout();
	void	LoadAccounts();
	void	LoadSnapshots();
	void	LoadPackages();
	void	SetStatus(const QString& Text, bool bError = false);
	void	SetBusy(bool bBusy);
	void	RunSwitchPackage(const QString& Package, const QString& Password);
	// 统一的异步执行入口：Op 决定完成时怎么解释结果（restore / purity-apply / purity-capture / logout）
	void	RunBridge(const QStringList& Args, const QString& Password, const QString& Op, const QString& BusyText);
	QString CurrentBoxName() const;
	QString SelectedAccountHash() const;
	QString SelectedSnapshot() const;
	QString SelectedSnapshotRow();	// 快照 Tab 中选中行的快照 id（不限账号行）
	QString SelectedPackageName() const;
	QJsonObject ExecCommand(const QStringList& Args, const QString& Password = QString());

	QString			m_BoxName;
	CAccountBridge*	m_pBridge;

	QComboBox*		m_pBoxCombo;
	QTabWidget*		m_pTabs;
	QTreeWidget*	m_pSnapTree;
	QTreeWidget*	m_pAccountTree;
	QTreeWidget*	m_pPackageTree;

	QPushButton*	m_pBtnSave;
	QPushButton*	m_pBtnSaveSnap;
	QPushButton*	m_pBtnSwitch;
	QPushButton*	m_pBtnExport;
	QPushButton*	m_pBtnImport;
	QPushButton*	m_pBtnDelete;	// 删除此包
	QPushButton*	m_pBtnPrepare;
	QPushButton*	m_pBtnFinish;
	QPushButton*	m_pBtnCompare;	// 比较
	QPushButton*	m_pBtnBind;		// 绑定
	QPushButton*	m_pBtnExtract;	// 提取（绑定前禁用）
	QPushButton*	m_pBtnSetBase;	// 设为原始镜像
	QPushButton*	m_pBtnDelSnap;	// 删除快照
	QPushButton*	m_pBtnLogout;	// 清除登录状态
	QPushButton*	m_pBtnPurity;	// 纯净状态

	// V3 账号模型：1 本体 + N 账号，快照链仅作内部比较用途
	QJsonArray		m_Snapshots;		// account snapshots 返回的原始 snapshots（供比较选择）
	QJsonArray		m_DiffAccounts;		// 上一次 account diff 的 accountsInDiff
	QString			m_BaseId;			// 比较基准快照 id（默认 base）
	QString			m_LiveId;			// 比较目标快照 id（默认 current）
	QString			m_BoundHash;		// 已绑定账号信息的 hash（非空才允许提取）
	QString			m_BoundDisplayName;
	QString			m_BoundPhone;

	QLabel*			m_pStatus;
	QProgressBar*	m_pProgress;
	QCheckBox*		m_pAutoBackup;		// 设置：切换账号前自动备份当前账号
	QString			m_PendingOp;		// 正在执行的操作类型
	bool			m_bLoadingSettings = false;	// 回填勾选状态时抑制 toggled
	bool			m_bBusy = false;
	QMetaObject::Connection m_ConnFinished;
	QMetaObject::Connection m_ConnFailed;
	QMetaObject::Connection m_ConnProgress;
};
