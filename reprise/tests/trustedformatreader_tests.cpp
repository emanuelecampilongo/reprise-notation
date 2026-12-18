// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "extensions/iextensionsession.h"
#include "project/internal/notationreadersregister.h"
#include "trustedformatreader.h"

using namespace reprise;
using namespace muse;
using namespace muse::extensions;
using namespace mu::project;

namespace {
class FakeProvider final : public IExtensionsRegister
{
public:
    void reload() override {}
    KnownCategories knownCategories() const override { return {}; }
    ManifestList manifestList(Filter) const override { return { entry }; }
    async::Notification manifestListChanged() const override { return {}; }
    bool exists(const ExtensionUri& uri) const override { return uri == entry.uri && entry.isValid(); }
    const Manifest& manifest(const ExtensionUri&) const override { return entry; }
    void setEnabled(const ExtensionUri&, bool enabled) override { active = enabled; }
    bool isEnabled(const ExtensionUri& uri) const override { return uri == entry.uri && active; }
    async::Channel<ExtensionUri> enabledChanged() const override { return {}; }

    Manifest entry;
    bool active = false;
};

class NativeSpy final : public INotationReader
{
public:
    Ret read(mu::engraving::MasterScore*, const io::path_t& path, const Options&) override
    {
        ++count;
        lastOutput = path.toQString();
        QFile file(lastOutput);
        return Ret(file.open(QIODevice::ReadOnly) && file.readAll() == expected);
    }
    int count = 0;
    QString lastOutput;
    QByteArray expected = "<score-partwise version=\"4.0\"><part-list/></score-partwise>";
};

class TrustedFormatReaderTests : public testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_TRUE(work.isValid());
        ASSERT_TRUE(QDir(work.path()).mkdir("bundle"));
        spec.bundleDirectory = QDir(work.filePath("bundle")).canonicalPath();
        spec.executableName = "fake-reader.exe";
        spec.uri = Uri("extension://test/reader");
        spec.format = { "Test file", { "readerfixture" } };
        ASSERT_TRUE(write(helperPath(), helper));
        QFile helperFile(helperPath());
        ASSERT_TRUE(helperFile.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        spec.executableSha256 = QCryptographicHash::hash(helper, QCryptographicHash::Sha256);
        ASSERT_TRUE(write(inputPath(), input));
        provider->entry.uri = spec.uri;
        provider->entry.type = ExtensionType::Macros;
        ASSERT_TRUE(write(manifestPath(), manifestBytes));
        spec.manifestSha256 = QCryptographicHash::hash(manifestBytes, QCryptographicHash::Sha256);
        provider->entry.path = io::path_t(manifestPath());
        registry->reg({ "musicxml" }, native);
    }

    bool write(const QString& path, const QByteArray& bytes)
    {
        QFile file(path);
        return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size();
    }

    QString helperPath() const { return QDir(spec.bundleDirectory).filePath(spec.executableName); }
    QString manifestPath() const { return QDir(spec.bundleDirectory).filePath("manifest.json"); }
    QString inputPath() const { return work.filePath("source.readerfixture"); }

    TrustedFormatRegistration::Converter fake()
    {
        return [this](const QString& program, const QString& scratch, const QByteArray& bytes, const auto& eligible, QByteArray& xml) {
            ++calls;
            lastScratch = scratch;
            EXPECT_EQ(program, helperPath());
            EXPECT_EQ(bytes, input);
            EXPECT_TRUE(eligible());
            xml = produced;
            if (disableDuringConversion) {
                provider->active = false;
            }
            return Ret(Ret::Code::Ok);
        };
    }

    QTemporaryDir work;
    TrustedFormatReaderSpec spec;
    std::shared_ptr<FakeProvider> provider = std::make_shared<FakeProvider>();
    std::shared_ptr<NotationReadersRegister> registry = std::make_shared<NotationReadersRegister>();
    std::shared_ptr<NativeSpy> native = std::make_shared<NativeSpy>();
    QByteArray manifestBytes = "{\"uri\":\"extension://test/reader\"}";
    QByteArray input = "raw fixture bytes; do not modify";
    QByteArray helper = "deterministic executable placeholder; no shell launch";
    QByteArray produced = native->expected;
    bool disableDuringConversion = false;
    QString lastScratch;
    int calls = 0;
};

TEST_F(TrustedFormatReaderTests, ImportsThroughCapturedNativeReaderAndCleansScratch)
{
    auto registration = TrustedFormatRegistration::install(registry, provider, spec, fake());
    ASSERT_TRUE(registration);
    EXPECT_FALSE(registry->reader("readerfixture"));
    provider->active = true;
    auto delegated = registry->reader("readerfixture");
    ASSERT_TRUE(delegated);
    EXPECT_TRUE(delegated->read(nullptr, io::path_t(inputPath())).success());
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(native->count, 1);
    EXPECT_FALSE(QFileInfo::exists(lastScratch));
    EXPECT_FALSE(QFileInfo::exists(native->lastOutput));
    QFile source(inputPath());
    ASSERT_TRUE(source.open(QIODevice::ReadOnly));
    EXPECT_EQ(source.readAll(), input);
    registration.reset();
    EXPECT_FALSE(registry->reader("readerfixture"));
    EXPECT_EQ(delegated->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::Cancel));
}

TEST_F(TrustedFormatReaderTests, CommittedFormatPreferenceGatesFilterReaderAndCachedReader)
{
    bool allowed = false;
    spec.userEnabled = [&allowed]() { return allowed; };
    provider->active = true;
    const auto registration = TrustedFormatRegistration::install(registry, provider, spec, fake());
    ASSERT_TRUE(registration);
    EXPECT_TRUE(registry->activeExtensionFormats().empty());
    EXPECT_FALSE(registry->reader("readerfixture"));
    EXPECT_TRUE(registry->reader("musicxml"));
    allowed = true;
    const auto formats = registry->activeExtensionFormats();
    ASSERT_EQ(formats.size(), 1u);
    EXPECT_EQ(formats.front().label, "Test file");
    const auto cached = registry->reader("readerfixture");
    ASSERT_TRUE(cached);
    EXPECT_TRUE(cached->read(nullptr, io::path_t(inputPath())).success());
    allowed = false;
    EXPECT_TRUE(registry->activeExtensionFormats().empty());
    EXPECT_FALSE(registry->reader("readerfixture"));
    EXPECT_EQ(cached->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::Cancel));
    EXPECT_EQ(native->count, 1);
    allowed = true;
    EXPECT_TRUE(registry->reader("readerfixture"));
    provider->active = false;
    EXPECT_FALSE(registry->reader("readerfixture"));
}

TEST_F(TrustedFormatReaderTests, RejectsChangedExecutableAndCopiedOrDisabledBundle)
{
    auto registration = TrustedFormatRegistration::install(registry, provider, spec, fake());
    ASSERT_TRUE(registration);
    provider->active = true;
    auto delegated = registry->reader("readerfixture");
    ASSERT_TRUE(delegated);
    ASSERT_TRUE(write(helperPath(), "modified after registration"));
    EXPECT_EQ(delegated->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::NotAllowed));
    provider->entry.path = io::path_t(work.path());
    EXPECT_FALSE(registry->reader("readerfixture"));
    EXPECT_EQ(delegated->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::Cancel));
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(native->count, 0);
}

TEST_F(TrustedFormatReaderTests, RejectsDtdAndUntrustedOutputWithoutCallingNative)
{
    auto registration = TrustedFormatRegistration::install(registry, provider, spec, fake());
    ASSERT_TRUE(registration);
    provider->active = true;
    const auto delegated = registry->reader("readerfixture");
    ASSERT_TRUE(delegated);
    produced = "<!DOCTYPE score-partwise SYSTEM 'blocked.dtd'><score-partwise/>";
    EXPECT_EQ(delegated->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::BadData));
    produced = "<unrelated/>";
    EXPECT_EQ(delegated->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::BadData));
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(native->count, 0);
    EXPECT_FALSE(QFileInfo::exists(lastScratch));
}

TEST_F(TrustedFormatReaderTests, RechecksEnablementBeforeCommittingToNative)
{
    auto registration = TrustedFormatRegistration::install(registry, provider, spec, fake());
    ASSERT_TRUE(registration);
    provider->active = true;
    disableDuringConversion = true;
    const auto delegated = registry->reader("readerfixture");
    ASSERT_TRUE(delegated);
    EXPECT_EQ(delegated->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::Cancel));
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(native->count, 0);
    EXPECT_FALSE(QFileInfo::exists(lastScratch));
}
TEST_F(TrustedFormatReaderTests, TrustsCanonicalManifestFileNotDirectoryAndRechecksHash)
{
    auto registration = TrustedFormatRegistration::install(registry, provider, spec, fake());
    ASSERT_TRUE(registration);
    provider->active = true;
    EXPECT_TRUE(registry->reader("readerfixture"));
    provider->entry.path = io::path_t(spec.bundleDirectory); // Regression: the loader never provides a directory.
    EXPECT_FALSE(registry->reader("readerfixture"));
    const QString alternate = QDir(spec.bundleDirectory).filePath("other.json");
    ASSERT_TRUE(write(alternate, manifestBytes));
    provider->entry.path = io::path_t(alternate);
    EXPECT_FALSE(registry->reader("readerfixture"));
    provider->entry.path = io::path_t(manifestPath());
    provider->entry.isRemovable = true;
    EXPECT_FALSE(registry->reader("readerfixture"));
    provider->entry.isRemovable = false;
    ASSERT_TRUE(write(manifestPath(), "modified after registration"));
    EXPECT_FALSE(registry->reader("readerfixture"));
    ASSERT_TRUE(write(manifestPath(), manifestBytes));
    EXPECT_TRUE(registry->reader("readerfixture"));
    provider->active = false;
    EXPECT_FALSE(registry->reader("readerfixture"));
    provider->active = true;
    EXPECT_TRUE(registry->reader("readerfixture"));
}

#ifdef REPRISE_TEST_READER_HELPER
TEST_F(TrustedFormatReaderTests, DirectChildUsesStdinAndPassesValidatedStdoutToNativeReader)
{
    const QString target = QDir(spec.bundleDirectory).filePath("direct-reader.exe");
    ASSERT_TRUE(QFile::copy(QStringLiteral(REPRISE_TEST_READER_HELPER), target));
    QFile bin(target);
    ASSERT_TRUE(bin.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    ASSERT_TRUE(bin.open(QIODevice::ReadOnly));
    spec.executableName = "direct-reader.exe";
    spec.executableSha256 = QCryptographicHash::hash(bin.readAll(), QCryptographicHash::Sha256);
    bin.close();
    provider->active = true;
    const auto registration = TrustedFormatRegistration::install(registry, provider, spec);
    ASSERT_TRUE(registration);
    const auto delegated = registry->reader("readerfixture");
    ASSERT_TRUE(delegated);
    EXPECT_TRUE(delegated->read(nullptr, io::path_t(inputPath())).success());
    EXPECT_EQ(native->count, 1);
    EXPECT_FALSE(QFileInfo::exists(native->lastOutput));
    ASSERT_TRUE(write(inputPath(), "invalid fixture input"));
    EXPECT_EQ(delegated->read(nullptr, io::path_t(inputPath())).code(), int(Ret::Code::BadData));
    EXPECT_EQ(native->count, 1);
}
#endif
}
