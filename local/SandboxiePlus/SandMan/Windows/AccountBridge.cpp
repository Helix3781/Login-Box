#include "stdafx.h"
#include "AccountBridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSharedPointer>
#include <QStringList>
#include <QTimer>

#define LOGINBOX_PASSWORD_ENV	"LOGINBOX_BACKUP_PASSWORD"

QString CAccountBridge::FindSbieBoxExe()
{
	QString EnvPath = qEnvironmentVariable("LOGINBOX_CLI");
	if (!EnvPath.isEmpty() && QFileInfo::exists(EnvPath))
		return QDir::toNativeSeparators(EnvPath);

	QString AppDir = QCoreApplication::applicationDirPath();

	QStringList Candidates;
	Candidates.append(AppDir + "/loginbox.exe");
	Candidates.append(AppDir + "/../loginbox.exe");

	foreach (const QString& Candidate, Candidates) {
		if (QFileInfo::exists(Candidate))
			return QDir::toNativeSeparators(QDir::cleanPath(Candidate));
	}

	return QString();
}

int CAccountBridge::CommandTimeout(const QStringList& Args)
{
	// restore / upgrade（prepare、finish）等待箱内进程退出，耗时较长
	foreach (const QString& Arg, Args) {
		QString Lower = Arg.toLower();
		if (Lower == "restore" || Lower == "upgrade" || Lower == "prepare")
			return 120000;
	}
	return 60000;
}

void CAccountBridge::ApplyPassword(QProcess* pProcess, const QString& Password)
{
	// 密码只进进程环境变量，不进命令行参数，避免出现在 argv / 命令行日志中
	QProcessEnvironment Env = QProcessEnvironment::systemEnvironment();
	if (Password.isEmpty())
		Env.remove(LOGINBOX_PASSWORD_ENV);
	else
		Env.insert(LOGINBOX_PASSWORD_ENV, Password);
	pProcess->setProcessEnvironment(Env);
}

QJsonObject CAccountBridge::ParseJsonOutput(const QString& StdOut, QString* Error)
{
	QJsonParseError ParseError;
	QJsonDocument Doc = QJsonDocument::fromJson(StdOut.toUtf8(), &ParseError);
	if (ParseError.error != QJsonParseError::NoError || !Doc.isObject()) {
		*Error = QString("解析 loginbox.exe 输出失败：%1").arg(ParseError.errorString());
		return QJsonObject();
	}
	return Doc.object();
}

CAccountBridge::CAccountBridge(QObject* parent)
	: QObject(parent)
{
}

QJsonObject CAccountBridge::RunSync(const QStringList& Args, QString* Error, const QString& Password)
{
	QString LocalError;
	QString* pError = Error ? Error : &LocalError;
	*pError = QString();

	QString Exe = FindSbieBoxExe();
	if (Exe.isEmpty()) {
		*pError = "未找到 loginbox.exe，请确认安装路径，或设置环境变量 LOGINBOX_CLI 指向它。";
		return QJsonObject();
	}

	QProcess Process;
	Process.setProgram(Exe);
	Process.setArguments(Args);
	ApplyPassword(&Process, Password);

	Process.start();
	if (!Process.waitForStarted(10000)) {
		*pError = QString("无法启动 loginbox.exe：%1").arg(Process.errorString());
		return QJsonObject();
	}

	if (!Process.waitForFinished(CommandTimeout(Args))) {
		Process.kill();
		Process.waitForFinished(5000);
		*pError = "loginbox.exe 执行超时，请稍后重试。";
		return QJsonObject();
	}

	QString StdOut = QString::fromUtf8(Process.readAllStandardOutput());
	QString StdErr = QString::fromUtf8(Process.readAllStandardError()).trimmed();

	if (Process.exitStatus() != QProcess::NormalExit || Process.exitCode() != 0) {
		*pError = StdErr.isEmpty()
			? QString("loginbox.exe 执行失败（退出码 %1）。").arg(Process.exitCode())
			: StdErr;
		return QJsonObject();
	}

	return ParseJsonOutput(StdOut, pError);
}

QJsonObject CAccountBridge::RunJson(const QStringList& Args, QString* Error)
{
	return RunSync(Args, Error);
}

void CAccountBridge::Run(const QStringList& Args, const QString& Password)
{
	QString Exe = FindSbieBoxExe();
	if (Exe.isEmpty()) {
		emit Failed("未找到 loginbox.exe，请确认安装路径，或设置环境变量 LOGINBOX_CLI 指向它。");
		return;
	}

	QProcess* pProcess = new QProcess(this);
	pProcess->setProgram(Exe);
	pProcess->setArguments(Args);
	ApplyPassword(pProcess, Password);

	QTimer* pTimer = new QTimer(pProcess);
	pTimer->setSingleShot(true);
	connect(pTimer, &QTimer::timeout, pProcess, [pProcess]() {
		if (pProcess->state() != QProcess::NotRunning)
			pProcess->kill();
	});
	pTimer->start(CommandTimeout(Args));

	connect(pProcess, &QProcess::errorOccurred, this, [pProcess, this](QProcess::ProcessError Error) {
		if (Error == QProcess::FailedToStart) {
			emit Failed(QString("无法启动 loginbox.exe：%1").arg(pProcess->errorString()));
			pProcess->deleteLater();
		}
	});

	connect(pProcess, &QProcess::finished, this,
		[pProcess, this](int ExitCode, QProcess::ExitStatus ExitStatus) {
			pProcess->deleteLater();

			QString StdOut = QString::fromUtf8(pProcess->readAllStandardOutput());
			QString StdErr = QString::fromUtf8(pProcess->readAllStandardError()).trimmed();

			if (ExitStatus != QProcess::NormalExit || ExitCode != 0) {
				emit Failed(StdErr.isEmpty()
					? QString("loginbox.exe 执行失败（退出码 %1）。").arg(ExitCode)
					: StdErr);
				return;
			}

			QString Error;
			QJsonObject Result = ParseJsonOutput(StdOut, &Error);
			if (Result.isEmpty())
				emit Failed(Error);
			else
				emit Finished(Result);
		});

	pProcess->start();
}

void CAccountBridge::RunWithProgress(const QStringList& Args, const QString& Password)
{
	QString Exe = FindSbieBoxExe();
	if (Exe.isEmpty()) {
		emit Failed("未找到 loginbox.exe，请确认安装路径，或设置环境变量 LOGINBOX_CLI 指向它。");
		return;
	}

	QProcess* pProcess = new QProcess(this);
	pProcess->setProgram(Exe);
	pProcess->setArguments(Args);
	ApplyPassword(pProcess, Password);

	// stderr 既承载进度行也承载错误文本：按行拆分，进度行走信号，其余留作错误。
	QSharedPointer<QString> pErrBuf = QSharedPointer<QString>::create();
	QSharedPointer<QStringList> pErrLines = QSharedPointer<QStringList>::create();

	auto pumpStderr = [this, pProcess, pErrBuf, pErrLines](bool bFlush) {
		if (pProcess->state() != QProcess::NotRunning || pProcess->bytesAvailable() > 0)
			pErrBuf->append(QString::fromUtf8(pProcess->readAllStandardError()));
		int idx;
		while ((idx = pErrBuf->indexOf('\n')) >= 0) {
			QString Line = pErrBuf->left(idx);
			pErrBuf->remove(0, idx + 1);
			Line = Line.trimmed();
			if (Line.isEmpty())
				continue;
			if (Line.startsWith("##LB-PROGRESS ")) {
				QStringList Parts = Line.mid(14).split(' ', Qt::SkipEmptyParts);
				if (!Parts.isEmpty()) {
					bool bOk = false;
					int Pct = Parts.first().toInt(&bOk);
					if (bOk)
						emit Progress(Pct, QStringList(Parts.mid(1)).join(' '));
				}
			} else {
				pErrLines->append(Line);
			}
		}
		if (bFlush) {
			QString Rest = pErrBuf->trimmed();
			if (!Rest.isEmpty())
				pErrLines->append(Rest);
			pErrBuf->clear();
		}
	};

	connect(pProcess, &QProcess::readyReadStandardError, this, [pumpStderr]() mutable {
		pumpStderr(false);
	});

	QTimer* pTimer = new QTimer(pProcess);
	pTimer->setSingleShot(true);
	connect(pTimer, &QTimer::timeout, pProcess, [pProcess]() {
		if (pProcess->state() != QProcess::NotRunning)
			pProcess->kill();
	});
	// 快照重置要拷几千个文件，给足时间（10 分钟），超时才 kill。
	pTimer->start(600000);

	connect(pProcess, &QProcess::errorOccurred, this, [pProcess, this](QProcess::ProcessError Error) {
		if (Error == QProcess::FailedToStart) {
			emit Failed(QString("无法启动 loginbox.exe：%1").arg(pProcess->errorString()));
			pProcess->deleteLater();
		}
	});

	connect(pProcess, &QProcess::finished, this,
		[pProcess, this, pumpStderr, pErrLines](int ExitCode, QProcess::ExitStatus ExitStatus) mutable {
			pumpStderr(true);
			pProcess->deleteLater();

			QString StdOut = QString::fromUtf8(pProcess->readAllStandardOutput());
			QString StdErr = pErrLines->join('\n').trimmed();

			if (ExitStatus != QProcess::NormalExit || ExitCode != 0) {
				emit Failed(StdErr.isEmpty()
					? QString("loginbox.exe 执行失败（退出码 %1）。").arg(ExitCode)
					: StdErr);
				return;
			}

			QString Error;
			QJsonObject Result = ParseJsonOutput(StdOut, &Error);
			if (Result.isEmpty())
				emit Failed(Error);
			else
				emit Finished(Result);
		});

	pProcess->start();
}
