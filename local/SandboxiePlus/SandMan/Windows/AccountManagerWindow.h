#pragma once

#include <QtWidgets/QDialog>
#include <QJsonObject>

class CAccountBridge;
class QComboBox;
class QLabel;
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
	void	OnUpgradePrepare();		// 升级准备
	void	OnUpgradeFinish();		// 升级核对

private:
	void	BuildLayout();
	void	LoadAccounts();
	void	LoadSnapshots();
	void	LoadPackages();
	void	SetStatus(const QString& Text, bool bError = false);
	QString CurrentBoxName() const;
	QString SelectedAccountHash() const;
	QString SelectedSnapshot() const;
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
	QPushButton*	m_pBtnPrepare;
	QPushButton*	m_pBtnFinish;

	QLabel*			m_pStatus;
};
