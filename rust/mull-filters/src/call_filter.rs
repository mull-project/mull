use mull_core::diagnostics::MullDiagnostics;
use mull_core::{diag_debug, diag_warning};
use regex::Regex;
use std::collections::HashMap;
use std::sync::RwLock;

/// Filter that excludes calls (and mutations inside their arguments) by qualified callee name.
pub struct CallFilter {
    patterns: Vec<Regex>,
    cache: RwLock<HashMap<String, bool>>,
}

impl CallFilter {
    /// Compile exclude-call regex patterns.
    /// Invalid patterns are logged as warnings and skipped.
    pub fn new(diag: &MullDiagnostics, exclude_calls: &[String], debug: bool) -> Self {
        let patterns = exclude_calls
            .iter()
            .filter_map(|pattern| {
                if debug {
                    diag_debug!(diag, "CallFilter: excluding: {}", pattern);
                }
                match Regex::new(pattern) {
                    Ok(re) => Some(re),
                    Err(e) => {
                        diag_warning!(
                            diag,
                            "Invalid regex for exclude-call: '{}' has been ignored. Error: {}",
                            pattern,
                            e
                        );
                        None
                    }
                }
            })
            .collect();
        Self {
            patterns,
            cache: RwLock::new(HashMap::new()),
        }
    }

    pub fn is_empty(&self) -> bool {
        self.patterns.is_empty()
    }

    pub fn is_excluded(&self, callee_name: &str) -> bool {
        if self.patterns.is_empty() {
            return false;
        }
        {
            let cache = self.cache.read().unwrap();
            if let Some(&excluded) = cache.get(callee_name) {
                return excluded;
            }
        }
        let excluded = self.patterns.iter().any(|re| re.is_match(callee_name));
        self.cache
            .write()
            .unwrap()
            .insert(callee_name.to_string(), excluded);
        excluded
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;
    use std::sync::{Arc, Mutex};

    struct SharedWriter(Arc<Mutex<Vec<u8>>>);

    impl Write for SharedWriter {
        fn write(&mut self, buf: &[u8]) -> std::io::Result<usize> {
            self.0.lock().unwrap().extend_from_slice(buf);
            Ok(buf.len())
        }
        fn flush(&mut self) -> std::io::Result<()> {
            Ok(())
        }
    }

    fn mock_diag() -> MullDiagnostics {
        MullDiagnostics::new()
    }

    #[test]
    fn test_empty_excludes_nothing() {
        let filter = CallFilter::new(&mock_diag(), &[], false);
        assert!(filter.is_empty());
        assert!(!filter.is_excluded("std::vector::reserve"));
    }

    #[test]
    fn test_exact_unanchored_and_operator_patterns() {
        let filter = CallFilter::new(
            &mock_diag(),
            &[
                "^std::vector::reserve$".to_string(),
                "^std::basic_string::reserve$".to_string(),
                "^my_log::".to_string(),
                "Stream::operator<<$".to_string(),
            ],
            false,
        );
        assert!(!filter.is_empty());
        assert!(filter.is_excluded("std::vector::reserve"));
        assert!(filter.is_excluded("std::basic_string::reserve"));
        assert!(filter.is_excluded("my_log::trace"));
        assert!(filter.is_excluded("my_log::detail::write"));
        assert!(filter.is_excluded("my_log::Stream::operator<<"));
        assert!(!filter.is_excluded("std::vector::push_back"));
        assert!(!filter.is_excluded("other::std::vector::reserve"));
    }

    #[test]
    fn test_invalid_regex_warns_and_is_ignored() {
        let buf = Arc::new(Mutex::new(Vec::new()));
        let diag = MullDiagnostics::with_writer(Box::new(SharedWriter(buf.clone())), false);
        let filter = CallFilter::new(
            &diag,
            &["[invalid".to_string(), "^std::vector::reserve$".to_string()],
            false,
        );
        assert!(!filter.is_empty());
        assert!(filter.is_excluded("std::vector::reserve"));
        assert!(!filter.is_excluded("std::vector::clear"));
        let output = String::from_utf8(buf.lock().unwrap().clone()).unwrap();
        assert!(output.contains("Invalid regex for exclude-call: '[invalid'"));
    }

    #[test]
    fn test_all_invalid_regexes_gives_empty_filter() {
        let filter = CallFilter::new(&mock_diag(), &["[invalid".to_string()], false);
        assert!(filter.is_empty());
        assert!(!filter.is_excluded("anything"));
    }

    #[test]
    fn test_caching() {
        let filter = CallFilter::new(&mock_diag(), &["^std::vector::reserve$".to_string()], false);
        assert!(filter.is_excluded("std::vector::reserve"));
        assert!(filter.is_excluded("std::vector::reserve"));
        let cache = filter.cache.read().unwrap();
        assert_eq!(cache.get("std::vector::reserve"), Some(&true));
    }
}
