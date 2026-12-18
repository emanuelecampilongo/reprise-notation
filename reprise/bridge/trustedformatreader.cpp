// SPDX-License-Identifier: GPL-3.0-only
#include "trustedformatreader.h"

#include <utility>

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QXmlStreamReader>

using namespace mu::project;
using namespace reprise;

namespace {
constexpr qint64 MAX_INPUT = 32 * 1024 * 1024;
constexpr qint64 MAX_XML = 16 * 1024 * 1024;
constexpr qint64 MAX_STDERR = 16 * 1024;
constexpr qint64 MAX_EXECUTABLE = 64 * 1024 * 1024;
constexpr int MAX_PROCESS_MS = 12000;
constexpr qint64 PIPE_CHUNK = 64 * 1024;

muse::Ret fail(muse::Ret::Code code)
{
    return muse::Ret(code);
}

bool verifiedManifest(const TrustedFormatReaderSpec& spec)
{

    const QFileInfo info(QDir(spec.bundleDirectory).filePath(QStringLiteral("manifest.json")));
    if (spec.manifestSha256.size() != 32 || !info.isFile() || info.isSymLink() || info.canonicalFilePath() != info.absoluteFilePath()
        || info.size() <= 0 || info.size() > 16384) {
        return false;
    }
    QFile file(info.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray bytes = file.read(16385);
    return bytes.size() <= 16384 && QCryptographicHash::hash(bytes, QCryptographicHash::Sha256) == spec.manifestSha256;
}

QString verifiedHelper(const TrustedFormatReaderSpec& spec, bool verifyBytes)
{
    const QDir bundle(spec.bundleDirectory);
    if (!bundle.isAbsolute() || bundle.canonicalPath() != spec.bundleDirectory) {
        return {};
    }
    const QFileInfo program(bundle.filePath(spec.executableName));
    if (!program.isFile() || !program.isExecutable() || program.isSymLink() || program.canonicalFilePath() != program.absoluteFilePath()
        || program.size() <= 0 || program.size() > MAX_EXECUTABLE) {
        return {};
    }
    if (verifyBytes) {
        QFile file(program.absoluteFilePath());
        QCryptographicHash digest(QCryptographicHash::Sha256);
        if (!file.open(QIODevice::ReadOnly) || !digest.addData(&file) || digest.result() != spec.executableSha256) {
            return {};
        }
    }
    return program.absoluteFilePath();
}

bool validateXml(const QByteArray& output)
{
    if (output.isEmpty() || output.size() > MAX_XML || output.contains('\0')) {
        return false;
    }
    QXmlStreamReader xml(output);
    int depth = 0;
    bool root = false;
    while (!xml.atEnd()) {
        switch (xml.readNext()) {
        case QXmlStreamReader::DTD:
        case QXmlStreamReader::EntityReference:
        case QXmlStreamReader::ProcessingInstruction:
            return false;
        case QXmlStreamReader::StartElement:
            if (++depth > 100) {
                return false;
            }
            if (!root) {
                root = xml.name() == QStringLiteral("score-partwise") && xml.namespaceUri().isEmpty();
                if (!root) {
                    return false;
                }
            }
            break;
        case QXmlStreamReader::EndElement:
            --depth;
            break;
        default:
            break;
        }
    }
    return root && depth == 0 && !xml.hasError();
}

muse::Ret launch(const QString& program, const QString& workingDirectory, const QByteArray& source,
                 const TrustedFormatRegistration::Continue& keepGoing, QByteArray& output)
{
    // One fixed executable. No shell, caller-controlled arguments, input path, or inherited user environment.
    QProcess process;
    QProcessEnvironment env;
#ifdef Q_OS_WIN
    // The Windows loader requires this. Do not copy PATH, plugin paths, proxy or credential variables.
    env.insert(QStringLiteral("SystemRoot"), qEnvironmentVariable("SystemRoot"));
    env.insert(QStringLiteral("PATH"), QString());
    env.insert(QStringLiteral("TMP"), QDir::toNativeSeparators(workingDirectory));
    env.insert(QStringLiteral("TEMP"), QDir::toNativeSeparators(workingDirectory));
#endif
    env.insert(QStringLiteral("TMPDIR"), workingDirectory);
    process.setProcessEnvironment(env);
    process.setWorkingDirectory(workingDirectory);
    process.setProgram(program);
    process.setArguments({});
    process.setProcessChannelMode(QProcess::SeparateChannels);

    QElapsedTimer clock;
    clock.start();
    process.start(QIODevice::ReadWrite);
    if (!process.waitForStarted(2000)) {
        return fail(muse::Ret::Code::NotSupported);
    }

    auto stop = [&process](muse::Ret::Code code) {
        process.kill();
        process.waitForFinished(1000);
        return fail(code);
    };
    qint64 inputOffset = 0;
    qint64 errorBytes = 0;
    bool inputClosed = false;
    while (true) {
        if (!keepGoing() || clock.elapsed() >= MAX_PROCESS_MS) {
            return stop(muse::Ret::Code::Cancel);
        }
        const QByteArray xml = process.readAllStandardOutput();
        errorBytes += process.readAllStandardError().size(); // Never report text containing input contents.
        if (output.size() + xml.size() > MAX_XML || errorBytes > MAX_STDERR) {
            return stop(muse::Ret::Code::BadData);
        }
        output += xml;
        if (process.state() == QProcess::NotRunning) {
            break;
        }
        if (!inputClosed && process.bytesToWrite() < PIPE_CHUNK) {
            const qint64 count = qMin(PIPE_CHUNK, qint64(source.size()) - inputOffset);
            if (count > 0) {
                const qint64 sent = process.write(source.constData() + inputOffset, count);
                if (sent <= 0) {
                    return stop(muse::Ret::Code::BadData);
                }
                inputOffset += sent;
            } else {
                process.closeWriteChannel();
                inputClosed = true;
            }
        }
        process.waitForReadyRead(15);
    }
    if (!inputClosed || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        return fail(muse::Ret::Code::BadData);
    }
    return muse::Ret(muse::Ret::Code::Ok);
}

class HelperReader final : public INotationReader
{
public:
    HelperReader(TrustedFormatReaderSpec spec, TrustedFormatRegistration::Continue eligible, INotationReaderPtr nativeImport,
                 TrustedFormatRegistration::Converter converter)
        : m_spec(std::move(spec)), m_eligible(std::move(eligible)), m_native(std::move(nativeImport)), m_converter(std::move(converter))
    {
    }

    muse::Ret read(mu::engraving::MasterScore* score, const muse::io::path_t& path, const Options& options) override
    {
        if (!m_eligible()) {
            return fail(muse::Ret::Code::Cancel);
        }
        const QString program = verifiedHelper(m_spec, true);
        if (program.isEmpty()) {
            return fail(muse::Ret::Code::NotAllowed);
        }
        QFile input(path.toQString());
        if (!QFileInfo(input).isFile() || !input.open(QIODevice::ReadOnly) || input.size() <= 0 || input.size() > MAX_INPUT) {
            return fail(muse::Ret::Code::BadData);
        }
        const QByteArray source = input.read(MAX_INPUT + 1);
        input.close();
        if (source.isEmpty() || source.size() > MAX_INPUT || input.error() != QFileDevice::NoError) {
            return fail(muse::Ret::Code::BadData);
        }

        QTemporaryDir job;
        if (!job.isValid()) {
            return fail(muse::Ret::Code::InternalError);
        }
        QByteArray xml;
        const auto result = m_converter(program, job.path(), source, m_eligible, xml);
        if (!result.success()) {
            return result;
        }
        if (!m_eligible()) {
            return fail(muse::Ret::Code::Cancel);
        }
        if (!validateXml(xml)) {
            return fail(muse::Ret::Code::BadData);
        }
        QFile out(job.filePath(QStringLiteral("output.musicxml")));
        if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly) || out.write(xml) != xml.size() || !out.flush()) {
            return fail(muse::Ret::Code::InternalError);
        }
        out.close();
        // This is the native reader captured at installation, never an extension lookup or a recursive Open.
        return m_native->read(score, muse::io::path_t(out.fileName()), options);
    }

private:
    TrustedFormatReaderSpec m_spec;
    TrustedFormatRegistration::Continue m_eligible;
    INotationReaderPtr m_native;
    TrustedFormatRegistration::Converter m_converter;
};
}

std::unique_ptr<TrustedFormatRegistration> TrustedFormatRegistration::install(
    const std::shared_ptr<Registry>& registry, const std::shared_ptr<muse::extensions::IExtensionsRegister>& provider,
    TrustedFormatReaderSpec spec, Converter converter)
{
    static const QRegularExpression name(QStringLiteral("^[a-zA-Z0-9][a-zA-Z0-9_.-]{0,79}$"));
    if (!registry || !provider || !spec.uri.isValid() || spec.executableSha256.size() != 32
        || !verifiedManifest(spec) || !name.match(spec.executableName).hasMatch() || verifiedHelper(spec, true).isEmpty()) {
        return {};
    }
    auto nativeImport = registry->nativeReader("musicxml");
    if (!nativeImport) {
        return {};
    }
    const std::weak_ptr<muse::extensions::IExtensionsRegister> weak = provider;
    const auto eligible = [weak, spec]() {
        auto current = weak.lock();
        if (!current || !current->isEnabled(spec.uri) || (spec.userEnabled && !spec.userEnabled())) {
            return false;
        }
        const auto& manifest = current->manifest(spec.uri);
        // IExtensionsRegister stores the manifest file, not the bundle directory used by ApiContext.
        const QFileInfo path(manifest.path.toQString());
        const QString expectedFile = QDir(spec.bundleDirectory).filePath(QStringLiteral("manifest.json"));
        return manifest.isValid() && manifest.uri == spec.uri && manifest.apiversion == 2 && !manifest.isRemovable
               && path.isAbsolute() && path.isFile() && !path.isSymLink() && path.absoluteFilePath() == expectedFile
               && path.canonicalPath() == spec.bundleDirectory && path.canonicalFilePath() == expectedFile
               && verifiedManifest(spec) && !verifiedHelper(spec, false).isEmpty();
    };
    auto format = spec.format;
    auto reader = std::make_shared<HelperReader>(std::move(spec), eligible, std::move(nativeImport),
                                                 converter ? std::move(converter) : launch);
    const auto token = registry->registerExtensionReader(std::move(format), std::move(reader), eligible);
    if (token == Registry::INVALID_EXTENSION_REGISTRATION) {
        return {};
    }
    return std::unique_ptr<TrustedFormatRegistration>(new TrustedFormatRegistration(registry, token));
}

TrustedFormatRegistration::TrustedFormatRegistration(std::weak_ptr<Registry> registry, Registry::ExtensionRegistration token)
    : m_registry(std::move(registry)), m_token(token)
{
}

TrustedFormatRegistration::~TrustedFormatRegistration()
{
    if (auto registry = m_registry.lock()) {
        registry->withdrawExtensionReader(m_token);
    }
}
