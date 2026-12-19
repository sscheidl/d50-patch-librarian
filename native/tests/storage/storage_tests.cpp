#include "application/bank_release.hpp"
#include "storage/file_io.hpp"
#include "storage/project_document.hpp"
#include "storage/project_json.hpp"
#include "support/test_data.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include <functional>
#include <limits>

using namespace d50;
using namespace d50::application;
using namespace d50::storage;
using namespace Qt::StringLiterals;

namespace {

QString fixture(const char* name) {
    return QString::fromStdWString(d50::testing::fixture_path(name).wstring());
}

QString legacy_fixture(const char* name) {
    return QString::fromStdWString(d50::testing::legacy_fixture_path(name).wstring());
}

QByteArray contents(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<unreadable>");
}

ByteVector to_bytes(const QByteArray& data) { return {data.begin(), data.end()}; }

using Edit = std::function<void(QJsonObject&)>;

Result<LoadedProject> parse_edited(const char* name, const Edit& edit) {
    auto root = QJsonDocument::fromJson(contents(fixture(name))).object();
    edit(root);
    return parse_project(QJsonDocument(root).toJson());
}

Edit in_slot(const qsizetype index, const QString& key, const QJsonValue& value) {
    return [=](QJsonObject& root) {
        auto slots = root[u"slots"_s].toArray();
        auto slot = slots[index].toObject();
        slot[key] = value;
        slots[index] = slot;
        root[u"slots"_s] = slots;
    };
}

}  // namespace

class StorageTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void reads_both_python_releases_data() {
        QTest::addColumn<QString>("file");
        QTest::addColumn<bool>("has_hashes");
        QTest::newRow("0.2.1") << fixture("project_v0_2_1.d50proj") << false;
        QTest::newRow("0.4.2") << fixture("project_v0_4_2.d50proj") << true;
    }

    // Expected values follow the editing steps in tests/tools/generate_fixtures.py.
    void reads_both_python_releases() {
        QFETCH(QString, file);
        QFETCH(bool, has_hashes);
        const auto loaded = parse_project(contents(file));
        QVERIFY(loaded.has_value());
        const auto& project = loaded.value().project;
        const auto bank = d50::testing::documented_bank();
        QCOMPARE(project.label, std::string("Synthetische Bank äöü 🎹"));
        QCOMPARE(project.source_name, std::string("documented_bank.syx"));
        QCOMPARE(project.next_sequence, 65U);
        QVERIFY(!project.slots[0]);
        QVERIFY(project.slots[4]->patch == bank.patches()[0]);
        QCOMPARE(project.slots[5]->patch.name(), std::string("Renamed-5"));
        QCOMPARE(project.slots[2]->category, std::string("Flächen"));
        QCOMPARE(project.slots[2]->rating, 5);
        QCOMPARE(project.slots[2]->notes, std::string("Zeile 1\nZeile 2 €"));
        QCOMPARE(project.slots[3]->rating, 1);
        QCOMPARE(project.slots[10]->rating, has_hashes ? 1 : 0);
        QVERIFY(project.slots[60]->patch == bank.patches()[2]);
        QCOMPARE(project.slots[60]->sequence, 64U);
        QCOMPARE(project.slots[63]->original_position, std::optional<std::size_t>(63));
        QCOMPARE(project.reverbs.size(), reverb_count);
        for (const auto& reverb : bank.reverbs()) QVERIFY(*project.reverbs.at(reverb.number()) == reverb);

        // 0.2.1 knew no reverb origin; it must not be invented from the open bank.
        const auto& with_bank_reverb = *project.slots[20];
        QVERIFY(with_bank_reverb.patch.uses_bank_reverb());
        QCOMPARE(project.reverb_status(with_bank_reverb),
                 has_hashes ? ReverbStatus::matching : ReverbStatus::source_missing);
        QVERIFY(loaded.value().needs_backup);
        QVERIFY(!loaded.value().notes.isEmpty());
    }

    void native_roundtrip_is_lossless() {
        auto loaded = parse_project(contents(fixture("project_v0_2_1.d50proj")));
        QVERIFY(loaded.has_value());
        BankEditor editor(loaded.value().project);
        QVERIFY(editor.accept_project_reverb({20}).has_value());
        const auto json = serialize_project(editor.project());
        const auto again = parse_project(json);
        QVERIFY(again.has_value());
        QVERIFY(again.value().project == editor.project());
        QVERIFY(!again.value().needs_backup);
        QVERIFY(again.value().notes.isEmpty());
        QCOMPARE(serialize_project(again.value().project), json);
        QCOMPARE(again.value().project.reverb_status(*again.value().project.slots[20]), ReverbStatus::accepted);
    }

    void stored_status_is_never_trusted() {
        const auto loaded = parse_edited("project_v0_4_2.d50proj",
                                         in_slot(20, u"reverb_dependency_hash"_s, QString(64, u'0')));
        QVERIFY(loaded.has_value());
        const auto& project = loaded.value().project;
        QCOMPARE(project.reverb_status(*project.slots[20]), ReverbStatus::conflict);
    }

    void unknown_fields_are_reported() {
        const auto loaded = parse_edited("project_v0_4_2.d50proj", in_slot(1, u"future"_s, 1));
        QVERIFY(loaded.has_value());
        QVERIFY(loaded.value().needs_backup);
        QVERIFY(loaded.value().notes.join(u' ').contains(u"future"_s));
    }

    void unknown_reverb_fields_are_reported_and_backed_up() {
        QTemporaryDir folder;
        const auto path = folder.filePath(u"hall.d50proj"_s);
        ProjectDocument source;
        QVERIFY(source.open(fixture("documented_bank.syx")).has_value());
        auto root = QJsonDocument::fromJson(serialize_project(source.project())).object();
        auto reverbs = root[u"reverbs"_s].toArray();
        auto first = reverbs[0].toObject();
        first[u"future_meta"_s] = u"keep me"_s;
        reverbs[0] = first;
        root[u"reverbs"_s] = reverbs;
        const auto json = QJsonDocument(root).toJson();
        QVERIFY(write_file({path, to_bytes(json)}, Overwrite::forbidden).has_value());

        ProjectDocument document;
        const auto report = document.open(path);
        QVERIFY(report.has_value());
        QVERIFY(report.value().notes.join(u'\n').contains(u"future_meta"_s));
        const auto backup = document.save();
        QVERIFY(backup.has_value());
        QVERIFY(!backup.value().isEmpty());
        QCOMPARE(contents(backup.value()), json);
        QVERIFY(!contents(path).contains("future_meta"));
    }

    // Whatever can be opened can be edited, saved and opened again.
    void accepted_sequences_survive_editing_data() {
        QTest::addColumn<qint64>("next");
        QTest::addColumn<qint64>("highest");
        constexpr auto limit = std::numeric_limits<qint64>::max() - 1;
        QTest::newRow("counter at the limit") << limit << qint64{64};
        QTest::newRow("counter below the limit") << limit - 1 << qint64{64};
        QTest::newRow("slot at the limit") << limit << limit;
        QTest::newRow("counter behind the slots") << qint64{0} << limit;
        QTest::newRow("ordinary counter behind the slots") << qint64{3} << qint64{64};
    }

    void accepted_sequences_survive_editing() {
        QFETCH(qint64, next);
        QFETCH(qint64, highest);
        QTemporaryDir folder;
        const auto path = folder.filePath(u"folge.d50proj"_s);
        auto root = QJsonDocument::fromJson(contents(fixture("project_v0_4_2.d50proj"))).object();
        root[u"next_sequence"_s] = next;
        in_slot(60, u"sequence"_s, highest)(root);
        QVERIFY(write_file({path, to_bytes(QJsonDocument(root).toJson())}, Overwrite::forbidden).has_value());

        ProjectDocument document;
        QVERIFY(document.open(path).has_value());
        QVERIFY(document.editor().initialize({0, 1, 2}).has_value());
        QVERIFY(document.save().has_value());
        ProjectDocument again;
        QVERIFY(again.open(path).has_value());
        QVERIFY(again.project() == document.project());
        // New patches are the latest ones, in the order they were added.
        const auto& slots = again.project().slots;
        QVERIFY(slots[60]->sequence < slots[0]->sequence);
        QVERIFY(slots[0]->sequence < slots[1]->sequence);
        QVERIFY(slots[1]->sequence < slots[2]->sequence);
        QVERIFY(slots[2]->sequence < again.project().next_sequence);
    }

    void an_unreadable_result_never_replaces_the_file() {
        QTemporaryDir folder;
        const auto path = folder.filePath(u"gut.d50proj"_s);
        ProjectDocument document;
        document.create(u"Test"_s);
        QVERIFY(document.editor().initialize({0}).has_value());
        QVERIFY(document.save_as(path, Overwrite::forbidden).has_value());
        const auto before = contents(path);
        auto broken = document.project();
        broken.next_sequence = std::numeric_limits<std::uint64_t>::max();
        QVERIFY(document.editor().adopt(broken, "Defekt").has_value());
        QVERIFY(!document.save_as(path, Overwrite::confirmed).has_value());
        QCOMPARE(contents(path), before);
        QVERIFY(document.editor().is_dirty());
    }

    void a_vanished_legacy_file_does_not_block_saving() {
        QTemporaryDir folder;
        const auto path = folder.filePath(u"alt.d50proj"_s);
        QVERIFY(QFile::copy(fixture("project_v0_2_1.d50proj"), path));
        ProjectDocument document;
        QVERIFY(document.open(path).has_value());
        QVERIFY(QFile::remove(path));
        const auto saved = document.save();
        QVERIFY(saved.has_value());
        QVERIFY(saved.value().isEmpty());  // nothing was left to back up
        QVERIFY(QFile::exists(path));
    }

    void rejects_invalid_projects_data() {
        QTest::addColumn<Edit>("edit");
        QTest::addColumn<ErrorCode>("code");
        const auto invalid = ErrorCode::invalid_project;
        const auto root = [](const QString& key, const QJsonValue& value) -> Edit {
            return [=](QJsonObject& object) { object[key] = value; };
        };
        QTest::newRow("format") << root(u"format"_s, u"other"_s) << invalid;
        QTest::newRow("schema") << root(u"schema_version"_s, 2) << ErrorCode::unsupported_schema;
        QTest::newRow("label") << root(u"label"_s, 5) << invalid;
        QTest::newRow("device") << root(u"device_id"_s, 32) << invalid;
        QTest::newRow("device text") << root(u"device_id"_s, u"1"_s) << invalid;
        QTest::newRow("sequence") << root(u"next_sequence"_s, -1) << invalid;
        QTest::newRow("slots missing") << root(u"slots"_s, QJsonArray()) << invalid;
        QTest::newRow("reverbs missing") << root(u"reverbs"_s, QJsonValue()) << invalid;
        QTest::newRow("reverb number") << root(u"reverbs"_s, QJsonArray{QJsonObject{{u"number"_s, 16}}}) << invalid;
        QTest::newRow("duplicate reverb") << Edit([](QJsonObject& object) {
            auto reverbs = object[u"reverbs"_s].toArray();
            reverbs.append(reverbs[0]);
            object[u"reverbs"_s] = reverbs;
        }) << invalid;
        QTest::newRow("rating") << in_slot(1, u"rating"_s, 7) << invalid;
        QTest::newRow("fractional rating") << in_slot(1, u"rating"_s, 1.5) << invalid;
        QTest::newRow("base64") << in_slot(1, u"raw"_s, u"%%%"_s) << invalid;
        QTest::newRow("short patch") << in_slot(1, u"raw"_s, u"AAAA"_s) << ErrorCode::missing_data;
        QTest::newRow("hash") << in_slot(1, u"reverb_dependency_hash"_s, u"ABC"_s) << invalid;
        QTest::newRow("position") << in_slot(1, u"original_position"_s, 64) << invalid;
        QTest::newRow("slot type") << Edit([](QJsonObject& object) {
            auto slots = object[u"slots"_s].toArray();
            slots[0] = 17;
            object[u"slots"_s] = slots;
        }) << invalid;
    }

    void rejects_invalid_projects() {
        QFETCH(Edit, edit);
        QFETCH(ErrorCode, code);
        const auto loaded = parse_edited("project_v0_4_2.d50proj", edit);
        QVERIFY(!loaded.has_value());
        QCOMPARE(loaded.error().code, code);
        QVERIFY(!loaded.error().message.empty());
    }

    void rejects_broken_json_and_oversized_files() {
        QCOMPARE(parse_project("{").error().code, ErrorCode::invalid_project);
        QCOMPARE(parse_project("[]").error().code, ErrorCode::invalid_project);
        QCOMPARE(parse_project(QByteArray(max_project_file_size + 1, ' ')).error().code, ErrorCode::input_too_large);
        QTemporaryDir folder;
        const auto path = folder.filePath(u"large.bin"_s);
        QVERIFY(write_file({path, ByteVector(101)}, Overwrite::forbidden).has_value());
        QCOMPARE(read_file(path, 100).error().code, ErrorCode::input_too_large);
        QCOMPARE(read_file(path, 101).value().size(), 101U);
        QCOMPARE(read_file(folder.filePath(u"missing"_s), 10).error().code, ErrorCode::io_error);
    }

    void writing_never_overwrites_without_confirmation() {
        QTemporaryDir folder;
        const auto first = folder.filePath(u"a.syx"_s);
        const auto second = folder.filePath(u"b.syx"_s);
        QVERIFY(write_file({second, ByteVector{1}}, Overwrite::forbidden).has_value());
        const std::vector<OutputFile> files{{first, ByteVector{2}}, {second, ByteVector{3}}};
        QCOMPARE(existing_targets(files), QStringList{u"b.syx"_s});
        QCOMPARE(write_files(files, Overwrite::forbidden).error().code, ErrorCode::target_exists);
        QVERIFY(!QFile::exists(first));
        QCOMPARE(contents(second), QByteArray("\1"));
        QVERIFY(write_files(files, Overwrite::confirmed).has_value());
        QCOMPARE(contents(second), QByteArray("\3"));
    }

    void failing_batch_leaves_existing_files_untouched() {
        QTemporaryDir folder;
        const auto good = folder.filePath(u"a.syx"_s);
        QVERIFY(write_file({good, ByteVector{1}}, Overwrite::forbidden).has_value());
        const auto unreachable = folder.filePath(u"missing/b.syx"_s);
        const auto status = write_files({{good, ByteVector{2}}, {unreachable, ByteVector{2}}}, Overwrite::confirmed);
        QCOMPARE(status.error().code, ErrorCode::io_error);
        // Shareable message: no directory.
        QVERIFY(!QString::fromStdString(status.error().message).contains(folder.path()));
        QCOMPARE(contents(good), QByteArray("\1"));
        QCOMPARE(QDir(folder.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);
    }

    void document_protects_legacy_project_before_first_save() {
        QTemporaryDir folder;
        const auto path = folder.filePath(u"alt.d50proj"_s);
        QVERIFY(QFile::copy(fixture("project_v0_2_1.d50proj"), path));
        const auto original = contents(path);

        ProjectDocument document;
        QVERIFY(document.open(path).has_value());
        QVERIFY(!document.editor().is_dirty());
        QVERIFY(document.editor().rename(5, "Neu").has_value());
        const auto saved = document.save();
        QVERIFY(saved.has_value());
        QCOMPARE(QFileInfo(saved.value()).fileName(), u"alt.backup.d50proj"_s);
        QCOMPARE(contents(saved.value()), original);
        QVERIFY(contents(path) != original);
        QVERIFY(!document.editor().is_dirty());
        // Only once, and later backups never replace an earlier one.
        QVERIFY(document.save().value().isEmpty());
        QCOMPARE(QFileInfo(create_backup(path).value()).fileName(), u"alt.backup-2.d50proj"_s);
    }

    void undoing_an_adopted_bank_returns_to_its_own_file() {
        QTemporaryDir folder;
        const auto old_path = folder.filePath(u"alt.d50proj"_s);
        const auto new_path = folder.filePath(u"neu.d50proj"_s);
        QVERIFY(QFile::copy(fixture("project_v0_2_1.d50proj"), old_path));
        const auto old_content = contents(old_path);

        ProjectDocument document;
        QVERIFY(document.open(old_path).has_value());
        QVERIFY(document.editor().adopt(BankProject{.label = "Empfangen"}, "Empfangene Bank").has_value());
        QVERIFY(document.path().isEmpty());
        QVERIFY(document.save_as(new_path, Overwrite::forbidden).has_value());
        const auto new_content = contents(new_path);

        QVERIFY(document.editor().undo());
        QCOMPARE(document.path(), old_path);
        const auto backup = document.save();
        QVERIFY(backup.has_value());
        QCOMPARE(contents(backup.value()), old_content);  // still the first save over the old release's file
        QCOMPARE(contents(new_path), new_content);
        QVERIFY(document.editor().redo());
        QCOMPARE(document.path(), new_path);
    }

    void messages_about_locked_files_name_no_directory() {
        QTemporaryDir folder;
        const auto path = folder.filePath(u"fest.syx"_s);
        QVERIFY(write_file({path, ByteVector{1}}, Overwrite::forbidden).has_value());
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ReadUser));
        const auto status = write_file({path, ByteVector{2}}, Overwrite::confirmed);
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadUser |
                                                QFileDevice::WriteUser));
        QVERIFY(!status.has_value());
        const auto message = QString::fromStdString(status.error().message);
        QVERIFY2(message.contains(u"fest.syx"_s), qPrintable(message));
        QVERIFY2(!message.contains(QFileInfo(folder.path()).fileName()), qPrintable(message));
        QCOMPARE(contents(path), QByteArray("\1"));
    }

    void a_project_too_large_to_reopen_is_not_saved() {
        QTemporaryDir folder;
        const auto path = folder.filePath(u"gross.d50proj"_s);
        ProjectDocument document;
        document.create(u"Test"_s);
        QVERIFY(document.editor().initialize({0}).has_value());
        QVERIFY(document.save_as(path, Overwrite::forbidden).has_value());
        const auto before = contents(path);
        QVERIFY(document.editor().update_metadata({0}, {.notes = std::string(9 * 1024 * 1024, 'x')}).has_value());
        QCOMPARE(document.save().error().code, ErrorCode::input_too_large);
        QCOMPARE(contents(path), before);
        QVERIFY(document.editor().is_dirty());
    }

    void failed_save_keeps_file_and_dirty_state() {
        QTemporaryDir folder;
        ProjectDocument document;
        document.create(u"Test"_s);
        QVERIFY(document.editor().initialize({0}).has_value());
        QCOMPARE(document.save().error().code, ErrorCode::io_error);
        const auto blocked = folder.filePath(u"ordner.d50proj"_s);
        QVERIFY(QDir().mkdir(blocked));
        QVERIFY(!document.save_as(blocked, Overwrite::confirmed).has_value());
        QVERIFY(document.editor().is_dirty());
        QVERIFY(document.path().isEmpty());
    }

    void failed_open_keeps_document() {
        ProjectDocument document;
        document.create(u"Offen"_s);
        QVERIFY(document.editor().initialize({0}).has_value());
        const auto before = document.project();
        for (const auto* name : {"corrupt_checksum.syx", "valid_partial_bank.syx", "foreign_sysex.syx"}) {
            const auto result = document.open(legacy_fixture(name));
            QVERIFY(!result.has_value());
            QVERIFY(QString::fromStdString(result.error().message).contains(QLatin1StringView(name)));
        }
        QVERIFY(document.project() == before);
        QVERIFY(document.editor().is_dirty());
    }

    void opens_banks_and_singles_as_unsaved_sources() {
        ProjectDocument document;
        QVERIFY(document.open(fixture("documented_bank.syx")).has_value());
        QCOMPARE(document.project().label, std::string("documented_bank"));
        QVERIFY(document.path().isEmpty());
        const auto bank = release_bank(document.project(), {}, ReleaseTarget::file);
        QVERIFY(bank.has_value());
        QVERIFY(serialize_bank(bank.value(), document.project().device_id) ==
                to_bytes(contents(fixture("documented_bank.syx"))));

        const auto report = document.open(legacy_fixture("valid_generated_single.syx"));
        QVERIFY(report.has_value());
        QVERIFY(!report.value().notes.isEmpty());  // synthetic filler outside the documented ranges
        QCOMPARE(document.project().occupied_count(), 1U);
        const auto files = single_patch_files(document.project(), {0, 1}, u"C:/x"_s);
        QCOMPARE(files.size(), 1U);
        QVERIFY(files[0].data == to_bytes(contents(legacy_fixture("valid_generated_single.syx"))));
    }

    void import_source_lists_patches_with_origin() {
        const auto source = read_import_source(fixture("documented_bank.syx"));
        QVERIFY(source.has_value());
        QCOMPARE(source.value().patches.size(), 64U);
        QCOMPARE(source.value().reverbs.size(), 16U);
        QCOMPARE(source.value().patches[20].origin.slot, std::optional<std::size_t>(20));
        QVERIFY(source.value().patches[20].origin.reverb_sha256.has_value());
        QVERIFY(!source.value().patches[0].origin.reverb_sha256.has_value());
    }

    void suggested_names_are_valid_windows_names() {
        const auto name = [](const char* label) {
            return suggested_file_name(BankProject{.label = label}, u"syx"_s);
        };
        QCOMPARE(name("Meine Bank"), u"Meine Bank.syx"_s);
        QCOMPARE(name("a/b:c?"), u"a-b-c-.syx"_s);
        QCOMPARE(name("con"), u"_con.syx"_s);
        QCOMPARE(name(" .. "), u"D-50-Bank.syx"_s);
        QCOMPARE(name("Flächen 1.2"), u"Flächen 1.2.syx"_s);
    }
};

QTEST_GUILESS_MAIN(StorageTests)
#include "storage_tests.moc"
