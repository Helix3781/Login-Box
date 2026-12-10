#pragma once

#include <QtWidgets/QDialog>
#include <QJsonObject>

class CAccountBridge;
class QLabel;
class QPushButton;
class QTabWidget;
class QTreeWidget;

// LoginBox 共享卷与服务发现管理界面（通过 CAccountBridge 调用 loginbox.exe）
class CLinkManagerWindow : public QDialog
{
	Q_OBJECT

public:
	CLinkManagerWindow(const QString& BoxName, QWidget* parent = Q_NULLPTR);
	~CLinkManagerWindow();

	static void ShowLinkManager(const QString& BoxName, QWidget* parent = Q_NULLPTR);

private slots:
	void	OnRefresh();
	void	OnVolumeCreate();
	void	OnVolumeAttach();
	void	OnVolumeDetach();
	void	OnVolumeRemove();
	void	OnLinkCreate();
	void	OnLinkRemove();

private:
	void	BuildLayout();
	void	LoadVolumes();
	void	LoadLinks();
	void	SetStatus(const QString& Text, bool bError = false);
	bool	Exec(const QStringList& Args, QJsonObject* Out = Q_NULLPTR, const QString& SuccessText = QString());
	QString SelectedVolume() const;
	QString SelectedLink() const;

	QString			m_BoxName;
	CAccountBridge*	m_pBridge;

	QLabel*			m_pDataRoot;
	QLabel*			m_pStatus;
	QTabWidget*		m_pTabs;
	QTreeWidget*	m_pVolumeTree;
	QTreeWidget*	m_pLinkTree;
};
