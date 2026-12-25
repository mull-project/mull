use crate::{ExecutionResult, ExecutionState, ExecutionStatus, Mutant};
use mull_core::diag_error;
use mull_core::diagnostics::MullDiagnostics;
use rusqlite::{
    params, Connection, OptionalExtension, Result as SqliteResult, Row, TransactionBehavior,
};
use std::collections::HashMap;
use std::path::Path;
use std::time::Duration;

// run_identity is set by the runner cache only
const CREATE_TABLES: &str = r#"
CREATE TABLE IF NOT EXISTS mutant (
  mutant_id TEXT,
  mutator TEXT,
  filename TEXT,
  directory TEXT,
  line_number INT,
  column_number INT,
  end_line_number INT,
  end_column_number INT,
  execution_status INT,
  exit_status INT,
  duration INT,
  stdout TEXT,
  stderr TEXT,
  mutation_replacement TEXT,
  run_identity TEXT,
  test_id TEXT
);

CREATE TABLE IF NOT EXISTS information (
  key TEXT,
  value TEXT
);
"#;

/// Columns of `mutant` in the order `CREATE_TABLES` defines them
const MUTANT_COLUMNS: &[&str] = &[
    "mutant_id",
    "mutator",
    "filename",
    "directory",
    "line_number",
    "column_number",
    "end_line_number",
    "end_column_number",
    "execution_status",
    "exit_status",
    "duration",
    "stdout",
    "stderr",
    "mutation_replacement",
    "run_identity",
    "test_id",
];

/// Columns of the cache tables in the order `CREATE_TABLES` / `prepare_cache` define them
const INFORMATION_COLUMNS: &[&str] = &["key", "value"];
const RUN_COLUMNS: &[&str] = &["identity", "fingerprint"];
const MUTANT_INDEX_COLUMNS: &[&str] = &["mutant_id", "mutation_replacement"];

const INSERT_MUTANT: &str = r#"
INSERT INTO mutant (
  mutant_id, mutator, filename, directory,
  line_number, column_number, end_line_number, end_column_number,
  execution_status, exit_status, duration,
  stdout, stderr, mutation_replacement, run_identity, test_id
) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16)
"#;

/// Columns of a stored result, in the order `read_result` expects
const RESULT_COLUMNS: &str =
    "mutant_id, mutation_replacement, execution_status, exit_status, duration, stdout, stderr, test_id";

/// Same columns for reports created before `test_id` was added
const LEGACY_RESULT_COLUMNS: &str =
    "mutant_id, mutation_replacement, execution_status, exit_status, duration, stdout, stderr";

/// (mutant id, replacement, result) from a row selected with `RESULT_COLUMNS`
fn read_result(row: &Row) -> SqliteResult<(String, String, ExecutionResult)> {
    read_result_with_test_id(row, Some(7))
}

/// (mutant id, replacement, result) from a row selected with `LEGACY_RESULT_COLUMNS`
fn read_result_legacy(row: &Row) -> SqliteResult<(String, String, ExecutionResult)> {
    read_result_with_test_id(row, None)
}

fn read_result_with_test_id(
    row: &Row,
    test_id_column: Option<usize>,
) -> SqliteResult<(String, String, ExecutionResult)> {
    Ok((
        row.get(0)?,
        row.get(1)?,
        ExecutionResult {
            status: ExecutionStatus::from_i32(row.get(2)?),
            exit_status: row.get(3)?,
            running_time: row.get(4)?,
            stdout_output: row.get(5)?,
            stderr_output: row.get(6)?,
            test_id: match test_id_column {
                Some(index) => row.get(index)?,
                None => None,
            },
        },
    ))
}

fn table_columns(conn: &Connection, table: &str) -> SqliteResult<Vec<String>> {
    let mut stmt = conn.prepare(&format!("PRAGMA table_info({})", table))?;
    let columns = stmt
        .query_map([], |row| row.get::<_, String>(1))?
        .collect::<SqliteResult<Vec<_>>>()?;
    Ok(columns)
}

fn index_columns(conn: &Connection, index: &str) -> SqliteResult<Vec<String>> {
    let mut stmt = conn.prepare(&format!("PRAGMA index_info({})", index))?;
    let columns = stmt
        .query_map([], |row| row.get::<_, String>(2))?
        .collect::<SqliteResult<Vec<_>>>()?;
    Ok(columns)
}

fn table_has_column(conn: &Connection, table: &str, column: &str) -> SqliteResult<bool> {
    Ok(table_columns(conn, table)?
        .iter()
        .any(|name| name == column))
}

/// `run_identity` is set for cached results, NULL in reports
fn insert_result(
    conn: &Connection,
    mutant: &Mutant,
    result: &ExecutionResult,
    run_identity: Option<&str>,
) -> SqliteResult<()> {
    let loc = &mutant.location;
    conn.prepare_cached(INSERT_MUTANT)?.execute(params![
        mutant.identifier,
        mutant.mutator,
        loc.filepath,
        "",
        loc.begin_line as i64,
        loc.begin_column as i64,
        loc.end_line as i64,
        loc.end_column as i64,
        result.status as i32,
        result.exit_status,
        result.running_time,
        result.stdout_output,
        result.stderr_output,
        mutant.replacement,
        run_identity,
        result.test_id,
    ])?;
    Ok(())
}

pub fn write_report(
    path: &str,
    busy_timeout: Duration,
    state: &ExecutionState,
) -> SqliteResult<()> {
    let mut conn = Connection::open(path)?;
    conn.busy_timeout(busy_timeout)?;
    conn.execute_batch(
        "PRAGMA journal_mode = OFF; PRAGMA synchronous = OFF; PRAGMA cache_size = 10000; PRAGMA temp_store = MEMORY;",
    )?;
    conn.execute_batch(CREATE_TABLES)?;
    ensure_report_schema(&conn)?;
    let tx = conn.transaction()?;
    {
        let mut stmt = tx.prepare_cached("INSERT INTO information (key, value) VALUES (?1, ?2)")?;
        for (key, value) in &state.info {
            stmt.execute([key, value])?;
        }
    }
    for (mutant, result) in &state.execution_results {
        insert_result(&tx, mutant, result, None)?;
    }
    tx.commit()
}

/// Reports are appended to, so an existing database may predate `test_id`
fn ensure_report_schema(conn: &Connection) -> SqliteResult<()> {
    if !table_has_column(conn, "mutant", "test_id")? {
        conn.execute_batch("ALTER TABLE mutant ADD COLUMN test_id TEXT")?;
    }
    Ok(())
}

/// Statuses that prove a mutant is killed regardless of which program ran it
fn killed_statuses() -> String {
    [
        ExecutionStatus::Failed,
        ExecutionStatus::Crashed,
        ExecutionStatus::AbnormalExit,
        ExecutionStatus::FailFast,
    ]
    .iter()
    .map(|s| (*s as i32).to_string())
    .collect::<Vec<_>>()
    .join(",")
}

/// A connection to a cache shared by concurrent runners
pub fn connect_cache(path: &Path, busy_timeout: Duration) -> SqliteResult<Connection> {
    let conn = Connection::open(path)?;
    conn.busy_timeout(busy_timeout)?;
    conn.execute_batch("PRAGMA journal_mode = WAL; PRAGMA synchronous = NORMAL;")?;
    Ok(conn)
}

/// Whether an existing cache has the schema this version of Mull expects
pub fn cache_schema_matches(conn: &Connection) -> SqliteResult<bool> {
    for (table, expected) in [
        ("mutant", MUTANT_COLUMNS),
        ("information", INFORMATION_COLUMNS),
        ("run", RUN_COLUMNS),
    ] {
        let actual = table_columns(conn, table)?;
        // A missing table gets created by `prepare_cache`
        if actual.is_empty() {
            continue;
        }
        if !actual
            .iter()
            .map(String::as_str)
            .eq(expected.iter().copied())
        {
            return Ok(false);
        }
    }
    let index = index_columns(conn, "mutant_by_id")?;
    if !index.is_empty()
        && !index
            .iter()
            .map(String::as_str)
            .eq(MUTANT_INDEX_COLUMNS.iter().copied())
    {
        return Ok(false);
    }
    Ok(true)
}

/// Drop cache tables created with an incompatible schema
pub fn reset_cache(conn: &Connection) -> SqliteResult<()> {
    let tx = conn.unchecked_transaction()?;
    tx.execute_batch(
        "DROP INDEX IF EXISTS mutant_by_id;
         DROP TABLE IF EXISTS mutant;
         DROP TABLE IF EXISTS information;
         DROP TABLE IF EXISTS run;",
    )?;
    tx.commit()
}

pub fn prepare_cache(conn: &Connection) -> SqliteResult<()> {
    conn.execute_batch(CREATE_TABLES)?;
    conn.execute_batch(
        "CREATE INDEX IF NOT EXISTS mutant_by_id ON mutant(mutant_id, mutation_replacement);
         CREATE TABLE IF NOT EXISTS run (identity TEXT PRIMARY KEY, fingerprint TEXT);",
    )
}

/// After a rebuild the run's results other than kills are stale: drops them, returns how many
pub fn refresh_run(
    conn: &mut Connection,
    identity: &str,
    fingerprint: &str,
) -> SqliteResult<usize> {
    let tx = conn.transaction_with_behavior(TransactionBehavior::Immediate)?;
    let recorded: Option<String> = tx
        .query_row(
            "SELECT fingerprint FROM run WHERE identity = ?1",
            [identity],
            |row| row.get(0),
        )
        .optional()?;
    let dropped = if recorded.as_deref() == Some(fingerprint) {
        0
    } else {
        tx.execute(
            &format!(
                "DELETE FROM mutant WHERE run_identity = ?1 AND execution_status NOT IN ({})",
                killed_statuses()
            ),
            [identity],
        )?
    };
    tx.execute(
        "INSERT INTO run (identity, fingerprint) VALUES (?1, ?2)
         ON CONFLICT(identity) DO UPDATE SET fingerprint = excluded.fingerprint",
        [identity, fingerprint],
    )?;
    tx.commit()?;
    Ok(dropped)
}

/// Own results and foreign kills, keyed by (mutant id, replacement)
pub fn load_cached(
    conn: &Connection,
    identity: &str,
) -> SqliteResult<HashMap<(String, String), ExecutionResult>> {
    // Own results and foreign kills compete on equal terms: the best status
    // priority wins and, on equal status, the oldest row (lowest rowid) wins.
    let mut grouped: HashMap<(String, String), Vec<ExecutionResult>> = HashMap::new();
    let mut stmt = conn.prepare(&format!(
        "SELECT {} FROM mutant WHERE run_identity = ?1 OR (run_identity != ?1 AND execution_status IN ({})) ORDER BY rowid ASC",
        RESULT_COLUMNS,
        killed_statuses()
    ))?;
    for row in stmt.query_map([identity], read_result)? {
        let (id, replacement, result) = row?;
        grouped.entry((id, replacement)).or_default().push(result);
    }
    Ok(grouped
        .into_iter()
        .map(|(key, results)| (key, select_execution_result(results)))
        .collect())
}

/// A kill recorded by another run, e.g. by a concurrent runner
pub fn foreign_kill(
    conn: &Connection,
    identity: &str,
    mutant: &Mutant,
) -> SqliteResult<Option<ExecutionResult>> {
    let mut stmt = conn.prepare_cached(&format!(
        "SELECT {} FROM mutant WHERE mutant_id = ?1 AND mutation_replacement = ?2 AND run_identity != ?3 AND execution_status IN ({}) ORDER BY rowid ASC",
        RESULT_COLUMNS,
        killed_statuses()
    ))?;
    let rows = stmt.query_map(
        [&mutant.identifier, &mutant.replacement, identity],
        read_result,
    )?;
    let mut results = Vec::new();
    for row in rows {
        let (_, _, result) = row?;
        results.push(result);
    }
    Ok(select_best(results))
}

pub fn store_cached(
    conn: &Connection,
    identity: &str,
    mutant: &Mutant,
    result: &ExecutionResult,
) -> SqliteResult<()> {
    insert_result(conn, mutant, result, Some(identity))
}

#[derive(Debug)]
struct RawReport {
    pub info: HashMap<String, String>,
    pub execution_results: HashMap<Mutant, Vec<ExecutionResult>>,
}

fn load_raw_report(diag: &MullDiagnostics, database_path: &str) -> SqliteResult<RawReport> {
    let conn = Connection::open(database_path)?;

    let mut info = HashMap::new();
    let mut stmt = conn.prepare("SELECT key, value FROM information")?;
    let rows = stmt.query_map([], |row| {
        Ok((row.get::<_, String>(0)?, row.get::<_, String>(1)?))
    })?;
    for row in rows {
        let (key, value) = row?;
        info.insert(key, value);
    }

    let mut execution_results: HashMap<Mutant, Vec<ExecutionResult>> = HashMap::new();
    let has_test_id = table_has_column(&conn, "mutant", "test_id")?;
    let rows = if has_test_id {
        let mut stmt = conn.prepare(&format!(
            "SELECT {} FROM mutant ORDER BY rowid ASC",
            RESULT_COLUMNS
        ))?;
        let rows = stmt.query_map([], read_result)?;
        rows.collect::<SqliteResult<Vec<_>>>()?
    } else {
        let mut stmt = conn.prepare(&format!(
            "SELECT {} FROM mutant ORDER BY rowid ASC",
            LEGACY_RESULT_COLUMNS
        ))?;
        let rows = stmt.query_map([], read_result_legacy)?;
        rows.collect::<SqliteResult<Vec<_>>>()?
    };
    for (identifier, replacement, execution_result) in rows {
        execution_results
            .entry(Mutant::from_identifier(diag, identifier, replacement))
            .or_default()
            .push(execution_result);
    }

    Ok(RawReport {
        info,
        execution_results,
    })
}

fn status_priority(status: ExecutionStatus) -> u8 {
    match status {
        ExecutionStatus::Failed => 0,
        ExecutionStatus::Crashed => 1,
        ExecutionStatus::Timedout => 2,
        ExecutionStatus::AbnormalExit => 3,
        ExecutionStatus::FailFast => 4,
        ExecutionStatus::NotCovered => 5,
        ExecutionStatus::DryRun => 6,
        ExecutionStatus::Passed => 7,
        ExecutionStatus::Invalid => 8,
    }
}
fn select_best(results: impl IntoIterator<Item = ExecutionResult>) -> Option<ExecutionResult> {
    let mut results = results.into_iter();
    let mut best = results.next()?;
    for result in results {
        if status_priority(result.status) < status_priority(best.status) {
            best = result;
        }
    }
    Some(best)
}

// In cases when the same mutant is run against different tests we are only concerned with a single
// most appropriate execution result which is determined by the execution status as defined above.
// Results are expected in rowid order, so on equal status the oldest row wins.
fn select_execution_result(results: Vec<ExecutionResult>) -> ExecutionResult {
    select_best(results).expect("Cannot select execution result. Is the vector empty?")
}
pub fn restore_execution_state(diag: &MullDiagnostics, database_path: &str) -> ExecutionState {
    let mut execution_state = ExecutionState::default();
    match load_raw_report(diag, database_path) {
        Ok(report) => {
            execution_state.info = report.info;
            for (mutant, results) in report.execution_results {
                execution_state
                    .execution_results
                    .insert(mutant, select_execution_result(results));
            }
            execution_state
        }
        Err(err) => {
            diag_error!(
                diag,
                "Cannot restore execution state from {}: {}",
                database_path,
                err
            );
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::SourceRange;
    use std::path::PathBuf;

    struct TempDb(PathBuf);

    impl TempDb {
        fn new(name: &str) -> Self {
            let path = std::env::temp_dir().join(format!(
                "mull-state-test-{}-{}.sqlite",
                name,
                std::process::id()
            ));
            let _ = std::fs::remove_file(&path);
            Self(path)
        }

        fn path(&self) -> &str {
            self.0.to_str().unwrap()
        }
    }

    impl Drop for TempDb {
        fn drop(&mut self) {
            let _ = std::fs::remove_file(&self.0);
        }
    }

    fn mutant() -> Mutant {
        mutant_at(1)
    }

    fn mutant_at(line: u64) -> Mutant {
        Mutant {
            identifier: format!("cxx_add_to_sub:/src/a.c:{}:2:{}:3", line, line),
            mutator: "cxx_add_to_sub".into(),
            location: SourceRange::new("/src/a.c".into(), line, 2, line, 3),
            replacement: "-".into(),
        }
    }

    const LEGACY_CREATE_TABLES: &str = r#"
CREATE TABLE mutant (
  mutant_id TEXT,
  mutator TEXT,
  filename TEXT,
  directory TEXT,
  line_number INT,
  column_number INT,
  end_line_number INT,
  end_column_number INT,
  execution_status INT,
  exit_status INT,
  duration INT,
  stdout TEXT,
  stderr TEXT,
  mutation_replacement TEXT,
  run_identity TEXT
);

CREATE TABLE information (
  key TEXT,
  value TEXT
);
"#;

    fn create_legacy_report(db: &TempDb, line: u64) {
        let conn = Connection::open(db.path()).unwrap();
        conn.execute_batch(LEGACY_CREATE_TABLES).unwrap();
        conn.execute(
            "INSERT INTO mutant (
                mutant_id, mutator, filename, directory, line_number, column_number,
                end_line_number, end_column_number, execution_status, exit_status,
                duration, stdout, stderr, mutation_replacement, run_identity
            ) VALUES (?1, ?2, '/src/a.c', '', ?3, 2, ?3, 3, 1, 1, 10, '', '', '-', NULL)",
            rusqlite::params![
                format!("cxx_add_to_sub:/src/a.c:{}:2:{}:3", line, line),
                "cxx_add_to_sub",
                line as i64,
            ],
        )
        .unwrap();
    }

    fn result(test_id: &str, status: ExecutionStatus) -> ExecutionResult {
        ExecutionResult {
            status,
            test_id: Some(test_id.into()),
            ..ExecutionResult::default()
        }
    }

    fn restore(db: &TempDb) -> ExecutionState {
        let diag = MullDiagnostics::with_writer(Box::new(std::io::sink()), false);
        restore_execution_state(&diag, db.path())
    }

    #[test]
    fn report_preserves_test_id() {
        let db = TempDb::new("preserve");
        let mutant = mutant();
        let mut state = ExecutionState::default();
        state
            .execution_results
            .insert(mutant, result("build/core-tests", ExecutionStatus::Failed));
        write_report(db.path(), Duration::from_secs(1), &state).unwrap();

        let restored = restore(&db);
        assert_eq!(restored.execution_results.len(), 1);
        let restored = restored.execution_results.values().next().unwrap();
        assert_eq!(restored.status, ExecutionStatus::Failed);
        assert_eq!(restored.test_id.as_deref(), Some("build/core-tests"));
    }

    #[test]
    fn restore_prefers_best_status_then_oldest_row() {
        let db = TempDb::new("select");
        let conn = Connection::open(db.path()).unwrap();
        conn.execute_batch(CREATE_TABLES).unwrap();
        let mutant = mutant();
        insert_result(
            &conn,
            &mutant,
            &result("survivor", ExecutionStatus::Passed),
            None,
        )
        .unwrap();
        insert_result(
            &conn,
            &mutant,
            &result("first-killer", ExecutionStatus::Failed),
            None,
        )
        .unwrap();
        insert_result(
            &conn,
            &mutant,
            &result("second-killer", ExecutionStatus::Failed),
            None,
        )
        .unwrap();
        insert_result(
            &conn,
            &mutant,
            &result("timeout", ExecutionStatus::Timedout),
            None,
        )
        .unwrap();

        let restored = restore(&db);
        let result = restored.execution_results.values().next().unwrap();
        assert_eq!(result.status, ExecutionStatus::Failed);
        assert_eq!(result.test_id.as_deref(), Some("first-killer"));
    }

    #[test]
    fn restore_prefers_higher_priority_status() {
        let db = TempDb::new("priority");
        let conn = Connection::open(db.path()).unwrap();
        conn.execute_batch(CREATE_TABLES).unwrap();
        let mutant = mutant();
        insert_result(
            &conn,
            &mutant,
            &result("survivor", ExecutionStatus::Passed),
            None,
        )
        .unwrap();
        insert_result(
            &conn,
            &mutant,
            &result("timedout", ExecutionStatus::Timedout),
            None,
        )
        .unwrap();

        let restored = restore(&db);
        let result = restored.execution_results.values().next().unwrap();
        assert_eq!(result.status, ExecutionStatus::Timedout);
        assert_eq!(result.test_id.as_deref(), Some("timedout"));
    }

    #[test]
    fn legacy_report_without_test_id_loads() {
        let db = TempDb::new("legacy-report");
        create_legacy_report(&db, 1);

        let restored = restore(&db);
        assert_eq!(restored.execution_results.len(), 1);
        let result = restored.execution_results.values().next().unwrap();
        assert_eq!(result.status, ExecutionStatus::Failed);
        assert_eq!(result.test_id, None);
    }

    #[test]
    fn report_write_upgrades_legacy_database() {
        let db = TempDb::new("legacy-append");
        create_legacy_report(&db, 1);

        let mut state = ExecutionState::default();
        state.execution_results.insert(
            mutant_at(2),
            result("build/core-tests", ExecutionStatus::Failed),
        );
        write_report(db.path(), Duration::from_secs(1), &state).unwrap();

        let restored = restore(&db);
        assert_eq!(restored.execution_results.len(), 2);
        let legacy = restored
            .execution_results
            .iter()
            .find(|(mutant, _)| mutant.location.begin_line == 1)
            .unwrap();
        assert_eq!(legacy.1.test_id, None);
        let added = restored
            .execution_results
            .iter()
            .find(|(mutant, _)| mutant.location.begin_line == 2)
            .unwrap();
        assert_eq!(added.1.test_id.as_deref(), Some("build/core-tests"));
    }

    #[test]
    fn cache_schema_check_covers_run_table_and_index() {
        let db = TempDb::new("cache-schema");
        let conn = Connection::open(db.path()).unwrap();
        conn.execute_batch(CREATE_TABLES).unwrap();
        assert!(cache_schema_matches(&conn).unwrap());

        conn.execute_batch("CREATE INDEX mutant_by_id ON mutant(mutant_id);")
            .unwrap();
        assert!(!cache_schema_matches(&conn).unwrap());
        conn.execute_batch("DROP INDEX mutant_by_id;").unwrap();

        conn.execute_batch("CREATE TABLE run (identity TEXT);")
            .unwrap();
        assert!(!cache_schema_matches(&conn).unwrap());
    }
}
