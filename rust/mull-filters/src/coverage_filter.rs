use crate::file_ranges::{FileRanges, Span};
use crate::{FilterDecision, MutantFilter};
use llvm_profparser::coverage::coverage_mapping::CoverageMapping;
use llvm_profparser::coverage::{
    Counter, CounterType, ExprKind, Expression, RegionKind, SourceLocation,
};
use mull_core::diagnostics::MullDiagnostics;
use mull_core::{diag_debug, diag_warning};
use mull_state::{ExecutionStatus, Mutant};
use std::collections::BTreeMap;
use std::path::{Path, PathBuf};

/// Filter that skips mutants in code not covered by tests
pub struct CoverageFilter {
    /// Covered and uncovered code per file
    ranges: CoverageRanges,
    /// Whether to include uncovered mutants anyway
    include_not_covered: bool,
}

impl CoverageFilter {
    /// Create a new coverage filter by loading coverage data from profile file and object files
    pub fn from_profile_path(
        diag: &MullDiagnostics,
        profile_path: &str,
        object_files: &[String],
        include_not_covered: bool,
        debug_coverage: bool,
    ) -> Self {
        let ranges = if profile_path.is_empty() {
            CoverageRanges::default()
        } else {
            load_coverage_from_profile_path(diag, profile_path, object_files, debug_coverage)
        };

        Self {
            ranges,
            include_not_covered,
        }
    }

    /// Create an empty coverage filter (no filtering)
    pub fn empty(include_not_covered: bool) -> Self {
        Self {
            ranges: CoverageRanges::default(),
            include_not_covered,
        }
    }

    /// Check if a mutant is covered by tests
    pub fn covered(&self, mutant: &Mutant) -> bool {
        // Covered by any function (template instantiations, inline copies) counts as covered;
        // code or a file without coverage data counts as covered too
        let location = &mutant.location;
        let contains = |ranges: &FileRanges| {
            ranges.contains(
                &location.filepath,
                location.begin_line,
                location.begin_column,
                true,
            ) == Some(true)
        };
        contains(&self.ranges.covered) || !contains(&self.ranges.uncovered)
    }
}

impl MutantFilter for CoverageFilter {
    fn filter_decision(
        &self,
        mutant: &Mutant,
        _diag: &MullDiagnostics,
        _debug: bool,
    ) -> FilterDecision {
        if self.covered(mutant) {
            FilterDecision::Keep
        } else if self.include_not_covered {
            // Not covered but user wants to see them in report
            FilterDecision::ReportAs(ExecutionStatus::NotCovered)
        } else {
            FilterDecision::Skip
        }
    }

    fn name(&self) -> &str {
        "coverage"
    }
}

/// Load coverage data from a profile path and object files
fn load_coverage_from_profile_path(
    diag: &MullDiagnostics,
    profile_path: &str,
    object_files: &[String],
    debug_coverage: bool,
) -> CoverageRanges {
    // Parse the instrumentation profile
    let profile = match llvm_profparser::parse(profile_path) {
        Ok(p) => p,
        Err(e) => {
            diag_warning!(
                diag,
                "Cannot read coverage profile '{}': {}",
                profile_path,
                e
            );
            return CoverageRanges::default();
        }
    };

    let mut object_paths = vec![];
    // Ignore objects without coverage info.
    for object in object_files {
        if has_coverage(object) {
            object_paths.push(PathBuf::from(object));
        } else if debug_coverage {
            diag_warning!(diag, "mull-coverage: no coverage mapping in '{}'", object);
        }
    }

    // Load coverage mapping from object files
    let coverage_mapping = match CoverageMapping::new(&object_paths, &profile, true) {
        Ok(cm) => cm,
        Err(e) => {
            diag_warning!(diag, "Cannot parse coverage mapping: {}", e);
            return CoverageRanges::default();
        }
    };

    // Segments with the innermost region's count, per file, from every function record
    let mut segments: BTreeMap<PathBuf, Vec<(Span, i64)>> = BTreeMap::new();
    for info in coverage_mapping.mapping_info_iter() {
        let info = match info {
            Ok(info) => info,
            Err(e) => {
                diag_warning!(diag, "Cannot parse coverage mapping: {}", e);
                continue;
            }
        };
        for function in &info.cov_fun {
            let paths = info.get_files_from_id(function.header.filenames_ref);
            let counts = match profile.find_record_by_hash(function.header.name_hash) {
                // A record from another build of this function is ignored, as in llvm-cov
                Some(record)
                    if record
                        .hash
                        .is_some_and(|hash| hash != function.header.fn_hash) =>
                {
                    continue;
                }
                Some(record) => record.record.counts.as_slice(),
                None => &[],
            };
            let mut counters = CounterValues::new(&function.expressions, counts);
            let mut regions_by_file: BTreeMap<usize, Vec<CountedRegion>> = BTreeMap::new();
            for region in &function.regions {
                // Branch regions count only one outcome, expansion and skipped ones have no count
                if region.kind != RegionKind::Code {
                    continue;
                }
                regions_by_file
                    .entry(region.file_id)
                    .or_default()
                    .push(CountedRegion::new(
                        &region.loc,
                        counters.evaluate(&region.count),
                    ));
            }
            for (file_id, regions) in regions_by_file {
                if let Some(path) = paths.get(file_id) {
                    segments
                        .entry(path.clone())
                        .or_default()
                        .extend(innermost_segments(regions));
                }
            }
        }
    }

    // A profile in which nothing at all was executed (a mismatch between the profile and the
    // objects, or tests that did not run) would mark every mutant as not covered.
    let any_hit = segments
        .values()
        .any(|file| file.iter().any(|&(_, count)| count > 0));
    if !any_hit {
        diag_warning!(
            diag,
            "The coverage report shows no executed code, coverage disabling filtering"
        );
        return CoverageRanges::default();
    }

    let mut ranges = CoverageRanges::default();
    for (file_path, file_segments) in &segments {
        let file_str = file_path.to_string_lossy().to_string();
        let abs_path = Path::new(&file_str)
            .canonicalize()
            .map(|p| p.to_string_lossy().to_string());

        // A fully covered file has to be found too, not just the files with gaps
        // Stored under both the path as written and the absolute path
        let paths: Vec<&str> = std::iter::once(file_str.as_str())
            .chain(abs_path.as_deref().ok())
            .collect();
        for path in &paths {
            ranges.covered.add_file(path);
            ranges.uncovered.add_file(path);
        }

        for &(span, count) in file_segments {
            let target = if count > 0 {
                &mut ranges.covered
            } else {
                if debug_coverage {
                    let (begin, end) = span.bounds();
                    diag_debug!(
                        diag,
                        "mull-coverage: {}:{}:{}:{}:{}",
                        file_str,
                        begin.0,
                        begin.1,
                        end.0,
                        end.1
                    );
                }
                &mut ranges.uncovered
            };
            for path in &paths {
                target.insert(path, span);
            }
        }
    }

    CoverageRanges {
        covered: ranges.covered.finish(),
        uncovered: ranges.uncovered.finish(),
    }
}

/// Code covered and not covered by tests; code in neither has no coverage data
#[derive(Default)]
struct CoverageRanges {
    covered: FileRanges,
    uncovered: FileRanges,
}

/// Bit 31 of the end column marks a gap region, which is otherwise a code region
const GAP_REGION_BIT: usize = 1 << 31;

/// A region with inclusive (line, column) bounds and its execution count
#[derive(Debug, Clone, Copy)]
struct CountedRegion {
    begin: (u64, u64),
    end: (u64, u64),
    count: i64,
}

impl CountedRegion {
    fn new(loc: &SourceLocation, count: i64) -> Self {
        // llvm_profparser reads a whole-line region as ending at usize::MAX
        let column_end = if loc.column_end == usize::MAX {
            u64::MAX
        } else {
            (loc.column_end & !GAP_REGION_BIT) as u64
        };
        Self {
            begin: (loc.line_start as u64, loc.column_start as u64),
            end: (loc.line_end as u64, column_end),
            count,
        }
    }
}

/// Position right after `position`
fn next_position((line, column): (u64, u64)) -> (u64, u64) {
    if column == u64::MAX {
        (line + 1, 0)
    } else {
        (line, column + 1)
    }
}

/// Position right before `position`; columns start at 1
fn previous_position((line, column): (u64, u64)) -> (u64, u64) {
    if column == 0 {
        (line - 1, u64::MAX)
    } else {
        (line, column - 1)
    }
}

/// Splits one function's regions in one file into disjoint spans, each with the count of the
/// innermost region covering it, like llvm-cov's segments.
fn innermost_segments(mut regions: Vec<CountedRegion>) -> Vec<(Span, i64)> {
    // Outer regions first; of identical ones the highest count ends up on top
    regions.sort_by(|lhs, rhs| {
        lhs.begin
            .cmp(&rhs.begin)
            .then(rhs.end.cmp(&lhs.end))
            .then(lhs.count.cmp(&rhs.count))
    });
    let mut boundaries: Vec<(u64, u64)> = regions
        .iter()
        .flat_map(|region| [region.begin, next_position(region.end)])
        .collect();
    boundaries.sort_unstable();
    boundaries.dedup();

    let mut segments = vec![];
    let mut open: Vec<&CountedRegion> = vec![];
    let mut next = 0;
    for window in boundaries.windows(2) {
        let (from, to) = (window[0], window[1]);
        while open
            .last()
            .is_some_and(|region| next_position(region.end) <= from)
        {
            open.pop();
        }
        while next < regions.len() && regions[next].begin == from {
            open.push(&regions[next]);
            next += 1;
        }
        if let Some(region) = open.last() {
            segments.push((Span::new(from, previous_position(to)), region.count));
        }
    }
    segments
}

/// Counter values of one function, expressions evaluated on demand
struct CounterValues<'a> {
    expressions: &'a [Expression],
    counts: &'a [u64],
    evaluated: Vec<Option<i64>>,
}

impl<'a> CounterValues<'a> {
    fn new(expressions: &'a [Expression], counts: &'a [u64]) -> Self {
        Self {
            expressions,
            counts,
            evaluated: vec![None; expressions.len()],
        }
    }

    fn evaluate(&mut self, counter: &Counter) -> i64 {
        let id = counter.id as usize;
        match counter.kind {
            CounterType::Zero => 0,
            CounterType::ProfileInstrumentation => {
                self.counts.get(id).map_or(0, |&count| count as i64)
            }
            CounterType::Expression(_) => {
                if let Some(Some(value)) = self.evaluated.get(id) {
                    return *value;
                }
                let Some(expression) = self.expressions.get(id) else {
                    return 0;
                };
                let (kind, lhs, rhs) = (expression.kind, expression.lhs, expression.rhs);
                let lhs = self.evaluate(&lhs);
                let rhs = self.evaluate(&rhs);
                let value = match kind {
                    ExprKind::Add => lhs.saturating_add(rhs),
                    ExprKind::Subtract => lhs.saturating_sub(rhs),
                };
                self.evaluated[id] = Some(value);
                value
            }
        }
    }
}

/// Check if an object file has coverage instrumentation, i.e. both the coverage map and the
/// coverage functions sections that llvm_profparser needs in order to read it.
pub fn has_coverage(object_path: &str) -> bool {
    use object::read::ReadCache;
    use object::{Object, ObjectSection};

    let Ok(file) = std::fs::File::open(object_path) else {
        return false;
    };

    // Reads only the headers instead of the whole file, which may be gigabytes of debug info.
    let cache = ReadCache::new(file);
    let Ok(object) = object::File::parse(&cache) else {
        return false;
    };

    // Section names differ per platform (__llvm_covmap on macOS and Linux, .lcovmap on Windows)
    let mut has_map = false;
    let mut has_functions = false;
    for section in object.sections() {
        if let Ok(name) = section.name() {
            has_map |= name.ends_with("llvm_covmap");
            has_functions |= name.ends_with("llvm_covfun");
        }
    }
    has_map && has_functions
}

#[cfg(test)]
mod tests {
    use super::*;
    use mull_state::SourceRange;

    fn mutant_at(filepath: &str, line: u64) -> Mutant {
        Mutant {
            identifier: format!("cxx_add_to_sub:{}:{}:1:{}:2", filepath, line, line),
            mutator: "cxx_add_to_sub".into(),
            location: SourceRange::new(filepath.into(), line, 1, line, 2),
            replacement: String::new(),
        }
    }

    fn filter_with(files: &[(&str, &[u64])]) -> CoverageFilter {
        let mut uncovered_ranges = FileRanges::default();
        for (path, lines) in files {
            uncovered_ranges.add_file(path);
            for &line in *lines {
                uncovered_ranges.insert(path, Span::new((line, 1), (line, 80)));
            }
        }
        CoverageFilter {
            ranges: CoverageRanges {
                covered: FileRanges::default(),
                uncovered: uncovered_ranges.finish(),
            },
            include_not_covered: false,
        }
    }

    #[test]
    fn fully_covered_file_ignores_file_with_the_same_name() {
        let filter = filter_with(&[("/src/a/util.cpp", &[]), ("/src/b/util.cpp", &[1, 2, 3])]);
        assert!(filter.covered(&mutant_at("/src/a/util.cpp", 2)));
        assert!(!filter.covered(&mutant_at("/src/b/util.cpp", 2)));
    }

    #[test]
    fn different_prefix_matches_on_the_longest_suffix() {
        let filter = filter_with(&[
            ("/build/a/util.cpp", &[]),
            ("/build/b/util.cpp", &[1, 2, 3]),
        ]);
        assert!(filter.covered(&mutant_at("/sandbox/1/a/util.cpp", 2)));
        assert!(!filter.covered(&mutant_at("/sandbox/1/b/util.cpp", 2)));
    }

    fn mutant_at_column(filepath: &str, line: u64, column: u64) -> Mutant {
        Mutant {
            identifier: format!(
                "cxx_add_to_sub:{}:{}:{}:{}:{}",
                filepath,
                line,
                column,
                line,
                column + 1
            ),
            mutator: "cxx_add_to_sub".into(),
            location: SourceRange::new(filepath.into(), line, column, line, column + 1),
            replacement: String::new(),
        }
    }

    fn filter_with_region(path: &str, begin: (u64, u64), end: (u64, u64)) -> CoverageFilter {
        let mut uncovered_ranges = FileRanges::default();
        uncovered_ranges.insert(path, Span::new(begin, end));
        CoverageFilter {
            ranges: CoverageRanges {
                covered: FileRanges::default(),
                uncovered: uncovered_ranges.finish(),
            },
            include_not_covered: false,
        }
    }

    #[test]
    fn no_coverage_data_counts_as_covered() {
        let filter = CoverageFilter::empty(false);
        assert!(filter.covered(&mutant_at("/src/main.c", 2)));
    }

    #[test]
    fn file_without_coverage_data_counts_as_covered() {
        let filter = filter_with(&[("/src/main.c", &[2])]);
        assert!(filter.covered(&mutant_at("/src/other.c", 2)));
    }

    #[test]
    fn single_line_region_respects_columns() {
        let filter = filter_with_region("/src/main.c", (14, 26), (14, 31));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 14, 22)));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 14, 25)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 14, 26)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 14, 31)));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 14, 32)));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 13, 26)));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 15, 26)));
    }

    #[test]
    fn multi_line_region_respects_columns_on_the_first_and_last_line_only() {
        let filter = filter_with_region("/src/main.c", (4, 16), (8, 6));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 4, 15)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 4, 16)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 6, 1)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 6, 200)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 8, 6)));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 8, 7)));
    }

    #[test]
    fn relative_path_matches_on_the_suffix() {
        let filter = filter_with(&[("./main.c", &[2])]);
        assert!(!filter.covered(&mutant_at("/src/main.c", 2)));
        assert!(filter.covered(&mutant_at("/src/main.c", 3)));
    }

    #[test]
    fn decision_depends_on_include_not_covered() {
        let diag = MullDiagnostics::with_writer(Box::new(std::io::sink()), false);
        let mut filter = filter_with(&[("/src/main.c", &[2])]);
        let covered = mutant_at("/src/main.c", 1);
        let not_covered = mutant_at("/src/main.c", 2);

        assert_eq!(
            filter.filter_decision(&covered, &diag, false),
            FilterDecision::Keep
        );
        assert_eq!(
            filter.filter_decision(&not_covered, &diag, false),
            FilterDecision::Skip
        );

        filter.include_not_covered = true;
        assert_eq!(
            filter.filter_decision(&covered, &diag, false),
            FilterDecision::Keep
        );
        assert_eq!(
            filter.filter_decision(&not_covered, &diag, false),
            FilterDecision::ReportAs(ExecutionStatus::NotCovered)
        );
    }

    #[test]
    fn ambiguous_file_name_counts_as_covered() {
        let filter = filter_with(&[("/build/a/util.cpp", &[2]), ("/build/b/util.cpp", &[2])]);
        assert!(filter.covered(&mutant_at("/sandbox/util.cpp", 2)));
    }

    fn region(begin: (u64, u64), end: (u64, u64), count: i64) -> CountedRegion {
        CountedRegion { begin, end, count }
    }

    fn filter_with_regions(path: &str, functions: &[&[CountedRegion]]) -> CoverageFilter {
        let mut ranges = CoverageRanges::default();
        for regions in functions {
            for (span, count) in innermost_segments(regions.to_vec()) {
                if count > 0 {
                    ranges.covered.insert(path, span);
                } else {
                    ranges.uncovered.insert(path, span);
                }
            }
        }
        CoverageFilter {
            ranges: CoverageRanges {
                covered: ranges.covered.finish(),
                uncovered: ranges.uncovered.finish(),
            },
            include_not_covered: false,
        }
    }

    #[test]
    fn executed_region_inside_unexecuted_region_is_covered() {
        // A switch body: zero-count gap region around the executed cases
        let filter = filter_with_regions(
            "/src/main.c",
            &[&[
                region((1, 43), (15, 2), 5),
                region((2, 17), (13, 14), 0),
                region((5, 3), (13, 14), 3),
                region((10, 3), (11, 17), 0),
            ]],
        );
        assert!(filter.covered(&mutant_at_column("/src/main.c", 6, 12)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 11, 14)));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 12, 5)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 2, 20)));
    }

    #[test]
    fn unexecuted_region_inside_executed_region_is_not_covered() {
        let filter = filter_with_regions(
            "/src/main.c",
            &[&[region((1, 1), (10, 1), 1), region((4, 5), (6, 5), 0)]],
        );
        assert!(filter.covered(&mutant_at_column("/src/main.c", 4, 4)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 4, 5)));
        assert!(!filter.covered(&mutant_at_column("/src/main.c", 6, 5)));
        assert!(filter.covered(&mutant_at_column("/src/main.c", 6, 6)));
    }

    #[test]
    fn code_executed_in_any_function_is_covered() {
        // Two instantiations of the same template, only one of them executed
        let filter = filter_with_regions(
            "/src/main.cpp",
            &[&[region((3, 10), (5, 2), 0)], &[region((3, 10), (5, 2), 2)]],
        );
        assert!(filter.covered(&mutant_at_column("/src/main.cpp", 4, 5)));
    }

    #[test]
    fn gap_bit_is_removed_from_the_end_column() {
        let loc = SourceLocation {
            line_start: 2,
            column_start: 17,
            line_end: 13,
            column_end: GAP_REGION_BIT | 14,
        };
        assert_eq!(CountedRegion::new(&loc, 0).end, (13, 14));

        let whole_line = SourceLocation {
            line_start: 2,
            column_start: 1,
            line_end: 2,
            column_end: usize::MAX,
        };
        assert_eq!(CountedRegion::new(&whole_line, 0).end, (2, u64::MAX));
    }

    #[test]
    fn expressions_are_evaluated_from_counters() {
        let counter = |id| Counter::instrumentation(id);
        let expression = |kind, lhs, rhs| {
            let mut expression = Expression::new(lhs, rhs);
            expression.set_kind(kind);
            expression
        };
        let subtract = Counter {
            kind: CounterType::Expression(ExprKind::Subtract),
            id: 0,
        };
        let add = Counter {
            kind: CounterType::Expression(ExprKind::Add),
            id: 1,
        };
        let expressions = [
            expression(ExprKind::Subtract, counter(0), counter(1)),
            expression(ExprKind::Add, subtract, counter(1)),
        ];
        let mut values = CounterValues::new(&expressions, &[5, 3]);
        assert_eq!(values.evaluate(&subtract), 2);
        assert_eq!(values.evaluate(&add), 5);
        assert_eq!(values.evaluate(&counter(7)), 0);
        assert_eq!(values.evaluate(&Counter::default()), 0);
    }

    /// A minimal relocatable ELF64 file with empty sections of the given names.
    fn elf_with_sections(names: &[&str]) -> Vec<u8> {
        let mut strtab = vec![0u8];
        let mut name_offsets = vec![];
        for name in names.iter().chain([&".shstrtab"]) {
            name_offsets.push(strtab.len() as u32);
            strtab.extend_from_slice(name.as_bytes());
            strtab.push(0);
        }
        let section_count = names.len() as u16 + 2; // null section + the named ones + .shstrtab
        let strtab_offset = 64 + 64 * section_count as u64;

        let mut elf = vec![0x7f, b'E', b'L', b'F', 2, 1, 1, 0];
        elf.resize(16, 0);
        elf.extend_from_slice(&1u16.to_le_bytes()); // e_type: ET_REL
        elf.extend_from_slice(&183u16.to_le_bytes()); // e_machine: EM_AARCH64
        elf.extend_from_slice(&1u32.to_le_bytes()); // e_version
        elf.extend_from_slice(&0u64.to_le_bytes()); // e_entry
        elf.extend_from_slice(&0u64.to_le_bytes()); // e_phoff
        elf.extend_from_slice(&64u64.to_le_bytes()); // e_shoff
        elf.extend_from_slice(&0u32.to_le_bytes()); // e_flags
        elf.extend_from_slice(&64u16.to_le_bytes()); // e_ehsize
        elf.extend_from_slice(&0u16.to_le_bytes()); // e_phentsize
        elf.extend_from_slice(&0u16.to_le_bytes()); // e_phnum
        elf.extend_from_slice(&64u16.to_le_bytes()); // e_shentsize
        elf.extend_from_slice(&section_count.to_le_bytes()); // e_shnum
        elf.extend_from_slice(&(section_count - 1).to_le_bytes()); // e_shstrndx

        elf.extend_from_slice(&[0u8; 64]); // null section
        for (index, name_offset) in name_offsets.iter().enumerate() {
            let is_strtab = index == names.len();
            elf.extend_from_slice(&name_offset.to_le_bytes()); // sh_name
            elf.extend_from_slice(&(if is_strtab { 3u32 } else { 1u32 }).to_le_bytes()); // sh_type
            elf.extend_from_slice(&0u64.to_le_bytes()); // sh_flags
            elf.extend_from_slice(&0u64.to_le_bytes()); // sh_addr
            elf.extend_from_slice(&(if is_strtab { strtab_offset } else { 0 }).to_le_bytes()); // sh_offset
            elf.extend_from_slice(&(if is_strtab { strtab.len() as u64 } else { 0 }).to_le_bytes()); // sh_size
            elf.extend_from_slice(&0u32.to_le_bytes()); // sh_link
            elf.extend_from_slice(&0u32.to_le_bytes()); // sh_info
            elf.extend_from_slice(&1u64.to_le_bytes()); // sh_addralign
            elf.extend_from_slice(&0u64.to_le_bytes()); // sh_entsize
        }
        elf.extend_from_slice(&strtab);
        elf
    }

    fn object_with_sections(file_name: &str, sections: &[&str]) -> String {
        let path = std::env::temp_dir().join(format!(
            "mull-coverage-filter-{}-{}",
            std::process::id(),
            file_name
        ));
        std::fs::write(&path, elf_with_sections(sections)).unwrap();
        path.to_string_lossy().to_string()
    }

    #[test]
    fn has_coverage_needs_map_and_functions() {
        let both = object_with_sections("both", &["__llvm_covmap", "__llvm_covfun"]);
        assert!(has_coverage(&both));
        let _ = std::fs::remove_file(both);
    }

    #[test]
    fn has_coverage_rejects_partial_mapping() {
        let map_only = object_with_sections("map-only", &["__llvm_covmap"]);
        assert!(!has_coverage(&map_only));
        let _ = std::fs::remove_file(map_only);

        let functions_only = object_with_sections("functions-only", &["__llvm_covfun"]);
        assert!(!has_coverage(&functions_only));
        let _ = std::fs::remove_file(functions_only);
    }

    #[test]
    fn has_coverage_rejects_object_without_coverage() {
        let none = object_with_sections("none", &[".text", "__llvm_prf_cnts"]);
        assert!(!has_coverage(&none));
        let _ = std::fs::remove_file(none);
    }

    #[test]
    fn has_coverage_rejects_missing_and_unparsable_files() {
        assert!(!has_coverage("/does/not/exist"));

        let text =
            std::env::temp_dir().join(format!("mull-coverage-filter-{}-text", std::process::id()));
        std::fs::write(&text, "not an object file").unwrap();
        assert!(!has_coverage(&text.to_string_lossy()));
        let _ = std::fs::remove_file(text);
    }
}
