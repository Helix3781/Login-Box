#pragma once

#include <QObject>
#include <QProcess>
#include <QJsonObject>

class CAccountBridge : public QObject
{
	Q_OBJECT

public:
	CAccountBridge(QObject* parent = Q_NULLPTR);

	// 异步执行一条 sbie-box 命令；password 经环境变量 LOGINBOX_BACKUP_PASSWORD 传入
	// （为空 QString 表示本次命令无需密码）
	void Run(const QStringList& Args, const QString& Password = QString());

	// 带进度的异步执行：loginbox.exe 在 stderr 上按
	//   ##LB-PROGRESS <percent> <message>
	// 逐行上报；其余 stderr 内容仍旧累积成错误文本。
	// 进度行会被剔除，不会混进 Failed 的错误消息里。
	void RunWithProgress(const QStringList& Args, const QString& Password = QString());

	// 同步执行（内部 QProcess::waitForFinished），用于对话框内的简单查询；
	// 成功返回 stdout 解析出的 JSON 对象，失败返回空对象且 *Error 带中文错误描述
	QJsonObject RunSync(const QStringList& Args, QString* Error, const QString& Password = QString());

	// LoginBox 各管理界面共用的 JSON 调用入口：执行 loginbox.exe 并解析 stdout；
	// Error 为空表示成功，否则带中文错误描述（UI 层不接触 ini/registry）
	QJsonObject RunJson(const QStringList& Args, QString* Error = Q_NULLPTR);

	// 按顺序探测 sbie-box.exe：环境变量 LOGINBOX_SBIEBOX ->
	// applicationDirPath()/sbie-box.exe -> applicationDirPath()/../sbie-box.exe
	// 返回空串表示找不到
	static QString FindSbieBoxExe();

signals:
	void Finished(const QJsonObject& Result);	// 退出码 0 且 JSON 解析成功
	void Failed(const QString& Error);			// 退出码非 0 / 启动失败 / JSON 解析失败
	void Progress(int Percent, const QString& Message);	// 仅 RunWithProgress 会发

private:
	static int		CommandTimeout(const QStringList& Args); // restore/upgrade 120s，其余 60s
	static void		ApplyPassword(QProcess* pProcess, const QString& Password);
	static QJsonObject ParseJsonOutput(const QString& StdOut, QString* Error);
};
