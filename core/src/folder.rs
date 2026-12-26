// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//! Supported files and how they form a queue

use std::cmp::Ordering;
use std::path::Path;

const VIDEO: &[&str] = &["mp4", "m4v", "mkv", "webm", "mov", "avi", "mpg", "mpeg", "ts", "mts", "m2ts", "ogv", "wmv", "flv", "3gp"];
const MUSIC: &[&str] = &["mp3", "flac", "ogg", "oga", "opus", "m4a", "m4b", "aac", "wav", "wma", "aif", "aiff", "ape", "wv", "mka"];
const SUBTITLES: &[&str] = &["srt", "ass", "ssa", "vtt", "sub"];

pub fn kind(path: &str) -> u8 {
    let suffix = Path::new(path).extension().map(|p| p.to_string_lossy().to_lowercase()).unwrap_or_default();
    [VIDEO, MUSIC, SUBTITLES].iter().position(|s| s.contains(&suffix.as_str())).map_or(0, |i| i as u8 + 1)
}

pub fn suffixes(kind: u8) -> Vec<String> {
    let list = match kind {
        1 => VIDEO,
        2 => MUSIC,
        3 => SUBTITLES,
        _ => &[],
    };
    list.iter().map(|p| p.to_string()).collect()
}

pub fn find(paths: &Vec<String>) -> Vec<String> {
    if let [single] = paths.as_slice() {
        let path = Path::new(single);
        if path.is_dir() {
            return in_folder(path, 0);
        }
        // The queue only takes files of the same kind as the opened one
        let mut queue = match (kind(single), path.parent()) {
            (d @ 1..=2, Some(folder)) => in_folder(folder, d),
            _ => vec![],
        };
        if !queue.contains(single) {
            queue = vec![single.clone()];
        }
        return queue;
    }
    paths.iter().flat_map(|c| if Path::new(c).is_dir() { in_folder(Path::new(c), 0) } else { vec![c.clone()] }).filter(|c| kind(c) != 3).collect()
}

fn in_folder(folder: &Path, only_kind: u8) -> Vec<String> {
    let Ok(entries) = std::fs::read_dir(folder) else { return vec![] };
    let mut found: Vec<(String, String)> = entries
        .flatten()
        .filter_map(|p| {
            let name = p.file_name().into_string().ok()?;
            let d = kind(&name);
            let matches = !name.starts_with('.') && matches!(d, 1..=2) && (only_kind == 0 || only_kind == d);
            (matches && p.path().is_file()).then(|| Some((name, p.path().to_str()?.to_string())))?
        })
        .collect();
    found.sort_by(|a, b| natural_order(&a.0, &b.0));
    found.into_iter().map(|(_, path)| path).collect()
}

/// Natural order: 2 before 10; case and accents ignored unless names are otherwise equal
fn natural_order(a: &str, b: &str) -> Ordering {
    let (x, y): (Vec<char>, Vec<char>) = (a.chars().map(base).collect(), b.chars().map(base).collect());
    let (mut i, mut j) = (0, 0);
    while i < x.len() && j < y.len() {
        let order = if x[i].is_ascii_digit() && y[j].is_ascii_digit() {
            let (c, d) = (number(&x, &mut i), number(&y, &mut j));
            c.len().cmp(&d.len()).then_with(|| c.cmp(d))
        } else {
            i += 1;
            j += 1;
            x[i - 1].cmp(&y[j - 1])
        };
        if order != Ordering::Equal {
            return order;
        }
    }
    (x.len() - i).cmp(&(y.len() - j)).then_with(|| a.cmp(b))
}

fn number<'a>(chars: &'a [char], i: &mut usize) -> &'a [char] {
    while *i < chars.len() && chars[*i] == '0' {
        *i += 1;
    }
    let beginning = *i;
    while *i < chars.len() && chars[*i].is_ascii_digit() {
        *i += 1;
    }
    &chars[beginning..*i]
}

fn base(z: char) -> char {
    match z.to_lowercase().next().unwrap_or(z) {
        'á' | 'ä' => 'a',
        'č' => 'c',
        'ď' => 'd',
        'é' | 'ě' => 'e',
        'í' => 'i',
        'ľ' | 'ĺ' => 'l',
        'ň' => 'n',
        'ó' | 'ö' | 'ô' => 'o',
        'ř' | 'ŕ' => 'r',
        'š' => 's',
        'ť' => 't',
        'ú' | 'ů' | 'ü' => 'u',
        'ý' => 'y',
        'ž' => 'z',
        m => m,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    #[test]
    fn kinds_by_extension() {
        assert_eq!(["a.MKV", "b.mp3", "c.srt", "d.txt", "mp4"].map(kind), [1, 2, 3, 0, 0]);
        assert!(suffixes(2).contains(&"flac".to_string()));
        assert!(suffixes(9).is_empty());
    }

    #[test]
    fn natural_sorting() {
        let mut names = vec!["Díl 10", "díl 2", "Dil 1", "Žába", "zebra", "díl 02b", "Čáp", "auto"];
        names.sort_by(|a, b| natural_order(a, b));
        assert_eq!(names, ["auto", "Čáp", "Dil 1", "díl 2", "díl 02b", "Díl 10", "Žába", "zebra"]);
        assert_eq!(natural_order("a", "a"), Ordering::Equal);
        // Same value written differently: order must still be unambiguous
        assert_ne!(natural_order("a1", "a01"), Ordering::Equal);
        assert_eq!(natural_order("99999999999999999999998", "99999999999999999999999"), Ordering::Less);
    }

    #[test]
    fn queue_from_folder() {
        let folder = std::env::temp_dir().join(format!("prehravac-slozka-{}", std::process::id()));
        fs::create_dir_all(folder.join("vnorena.mp4")).unwrap();
        for j in ["10.mp4", "2.mp4", "1.mkv", "pisen.mp3", "poznamky.txt", ".skryty.mp4"] {
            fs::write(folder.join(j), "").unwrap();
        }
        let path = |j: &str| folder.join(j).to_str().unwrap().to_string();
        assert_eq!(find(&vec![path("2.mp4")]), ["1.mkv", "2.mp4", "10.mp4"].map(path));
        assert_eq!(find(&vec![path("pisen.mp3")]), [path("pisen.mp3")]);
        assert_eq!(find(&vec![folder.to_str().unwrap().into()]).len(), 4);
        // Multiple files keep their order and an unknown file does not vanish silently
        assert_eq!(find(&vec![path("pisen.mp3"), path("1.mkv")]), ["pisen.mp3", "1.mkv"].map(path));
        assert_eq!(find(&vec![path("poznamky.txt")]), [path("poznamky.txt")]);
        assert_eq!(find(&vec!["/neni/tu.mp4".into()]), ["/neni/tu.mp4"]);
        fs::remove_dir_all(folder).unwrap();
    }
}
