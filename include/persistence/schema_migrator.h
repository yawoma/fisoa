#ifndef SCHEMA_MIGRATOR_H
#define SCHEMA_MIGRATOR_H

#include "SQLiteCpp/Database.h"

namespace fdao
{
/**
 * Versioned schema migrations, tracked with `PRAGMA user_version` (no separate
 * migration table). Each step runs in its own IMMEDIATE transaction together with
 * the version bump, so a failed step leaves the database at the previous version.
 * Migrations are forward-only.
 *
 * Version 0 = empty database, or a database created by the former per-DAO
 * create_table() calls (the step is idempotent: existing tables are kept).
 */
class SchemaMigrator    // NOLINT (cppcoreguidelines-special-member-functions)
{
public:
    static constexpr int LATEST_VERSION = 1;

    explicit SchemaMigrator(SQLite::Database& database);

    SchemaMigrator(const SchemaMigrator&)              = delete;
    SchemaMigrator&   operator=(const SchemaMigrator&) = delete;

    /// Current `PRAGMA user_version` of the database.
    [[nodiscard]] int current_version() const;

    /**
     * Applies all missing steps. Returns the resulting schema version, or -1 if a
     * step failed or if the database is newer than this build (LATEST_VERSION).
     */
    int               upgrade_to_latest();

private:
    void              apply_step(int version);

    SQLite::Database& m_db;
};
}    // namespace fdao

#endif    // SCHEMA_MIGRATOR_H
