// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//! Position memory: one line per file `ms<tab>path`, last played at the end

use std::fs::{self, File};
use std::io::Write;
use std::path::Path;

const MAX_RECORDS: usize = 200;

/// Worth resuming only for films or long shows, not songs or closing credits
fn is_worth_it(pos: i64, len: i64, video: bool) -> bool {
    let shortest = if video { 3 * 60_000 } else { 10 * 60_000 };
    let remainder = (len / 20).clamp(15_000, 120_000);
    len >= shortest && pos >= 10_000 && pos < len - remainder
}

fn load(memory: &Path) -> Vec<(i64, String)> {
    let contents = fs::read(memory).unwrap_or_default();
    String::from_utf8_lossy(&contents)
        .lines()
        .filter_map(|r| {
            let (ms, path) = r.split_once('\t')?;
            Some((ms.parse().ok().filter(|m| *m >= 0)?, expand(path)))
        })
        .collect()
}

fn pack(path: &str) -> String {
    path.replace('\\', "\\\\").replace('\n', "\\n").replace('\r', "\\r")
}

fn expand(text: &str) -> String {
    let mut ven = String::new();
    let mut chars = text.chars();
    while let Some(z) = chars.next() {
        ven.push(match z {
            '\\' => match chars.next() {
                Some('n') => '\n',
                Some('r') => '\r',
                differs => differs.unwrap_or('\\'),
            },
            z => z,
        });
    }
    ven
}

/// Write aside and rename, so an outage never leaves half a file
fn save(memory: &Path, records: &[(i64, String)]) -> std::io::Result<()> {
    if let Some(folder) = memory.parent() {
        fs::create_dir_all(folder)?;
    }
    let aside_path = memory.with_extension(format!("{}.fresh", std::process::id()));
    let write = || {
        let mut f = File::create(&aside_path)?;
        for (ms, path) in records {
            writeln!(f, "{ms}\t{}", pack(path))?;
        }
        f.sync_all()?;
        fs::rename(&aside_path, memory)
    };
    write().inspect_err(|_| drop(fs::remove_file(&aside_path)))
}

pub fn memory_position(memory: &str, file: &str) -> i64 {
    load(Path::new(memory)).into_iter().find(|z| z.1 == file).map_or(-1, |z| z.0)
}

pub fn memory_write(memory: &str, file: &str, pos: i64, len: i64, video: bool) -> bool {
    // Reread each time so two open windows do not overwrite each other
    let memory = Path::new(memory);
    let mut records = load(memory);
    let originally = records.clone();
    records.retain(|z| z.1 != file);
    if is_worth_it(pos, len, video) {
        records.push((pos, file.to_string()));
    }
    let extra = records.len().saturating_sub(MAX_RECORDS);
    records.drain(..extra);
    records == originally || save(memory, &records).is_ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    const HOUR: i64 = 3_600_000;

    fn file(name: &str) -> String {
        let folder = std::env::temp_dir().join(format!("prehravac-pamet-{}-{name}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        folder.join("hluboko/pozice.tsv").to_str().unwrap().to_string()
    }

    #[test]
    fn remembers_overwrites_and_forgets() {
        let p = file("base");
        assert_eq!(memory_position(&p, "/a.mkv"), -1);
        assert!(memory_write(&p, "/a.mkv", 60_000, HOUR, true));
        assert!(memory_write(&p, "/divny\n\\n\tnázev.mkv", 70_000, HOUR, true));
        assert!(memory_write(&p, "/a.mkv", 90_000, HOUR, true));
        assert_eq!(memory_position(&p, "/a.mkv"), 90_000);
        assert_eq!(memory_position(&p, "/divny\n\\n\tnázev.mkv"), 70_000);
        assert!(memory_write(&p, "/a.mkv", HOUR - 1000, HOUR, true));
        assert_eq!(memory_position(&p, "/a.mkv"), -1);
        assert_eq!(fs::read_dir(Path::new(&p).parent().unwrap()).unwrap().count(), 1);
    }

    #[test]
    fn short_and_beginning_not_remembered() {
        assert!(!is_worth_it(60_000, 120_000, true));
        assert!(!is_worth_it(5_000, HOUR, true));
        assert!(!is_worth_it(100_000, 275_000, false));
        assert!(is_worth_it(100_000, 275_000, true));
        assert!(is_worth_it(100_000, HOUR, false));
        assert!(!is_worth_it(100_000, 0, true));
    }

    #[test]
    fn count_is_limited_keeping_newest() {
        let p = file("pocet");
        for i in 0..MAX_RECORDS + 5 {
            memory_write(&p, &format!("/{i}"), 60_000, HOUR, true);
        }
        assert_eq!(load(Path::new(&p)).len(), MAX_RECORDS);
        assert_eq!(memory_position(&p, "/4"), -1);
        assert_eq!(memory_position(&p, "/5"), 60_000);
    }

    #[test]
    fn damaged_file_is_ok() {
        let p = file("damaged");
        fs::create_dir_all(Path::new(&p).parent().unwrap()).unwrap();
        fs::write(&p, b"nesmysl\n\xff\xfe\t/x\n-5\t/y\n61000\t/dobry\n").unwrap();
        assert_eq!(memory_position(&p, "/dobry"), 61_000);
        assert_eq!(memory_position(&p, "/y"), -1);
    }
}
