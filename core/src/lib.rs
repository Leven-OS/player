// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//! Player core without Qt: folder queue, order, position memory, times and album art

mod queue;
mod wrapper;
mod memory;
mod folder;

use queue::{new_queue, Queue};
use wrapper::wrapper;
use memory::{memory_position, memory_write};
use folder::{kind, find, suffixes};

#[cxx::bridge(namespace = "core")]
mod most {
    extern "Rust" {
        fn version() -> String;
        /// Time for display, same number of places for a given length so digits do not jump
        fn time(ms: i64, length_ms: i64) -> String;

        fn kind(path: &str) -> u8;
        fn suffixes(kind: u8) -> Vec<String>;
        /// One file queues its whole folder, a folder is scanned, more files keep their order
        fn find(paths: &Vec<String>) -> Vec<String>;

        type Queue;
        fn new_queue() -> Box<Queue>;
        fn apply(self: &mut Queue, files: Vec<String>, current: &str);
        fn count(self: &Queue) -> usize;
        fn file(self: &Queue, index: usize) -> String;
        fn current(self: &Queue) -> i32;
        fn go_over(self: &mut Queue, index: usize) -> bool;
        /// New index, or -1 at the end; `sam`: the file finished on its own
        fn following(self: &mut Queue, sam: bool) -> i32;
        fn previous(self: &mut Queue) -> i32;
        fn has_following(self: &Queue) -> bool;
        fn has_previous(self: &Queue) -> bool;
        fn set_random(self: &mut Queue, yes: bool, seed: u64);
        fn random(self: &Queue) -> bool;
        /// 0 no repeat, 1 whole queue, 2 one file
        fn set_recurrence(self: &mut Queue, how: u8);
        fn recurrence(self: &Queue) -> u8;

        fn memory_position(memory: &str, file: &str) -> i64;
        fn memory_write(memory: &str, file: &str, pos: i64, len: i64, video: bool) -> bool;

        fn wrapper(file: &str) -> Vec<u8>;
    }
}

pub fn version() -> String {
    env!("CARGO_PKG_VERSION").to_string()
}

pub fn time(ms: i64, length_ms: i64) -> String {
    let s = ms.max(0) / 1000;
    if s.max(length_ms / 1000) >= 3600 {
        format!("{}:{:02}:{:02}", s / 3600, s / 60 % 60, s % 60)
    } else {
        format!("{:02}:{:02}", s / 60, s % 60)
    }
}

#[cfg(test)]
mod tests {
    use super::time;

    #[test]
    fn version_not_blank() {
        assert!(!super::version().is_empty());
    }

    #[test]
    fn time_keeps_width_by_length() {
        assert_eq!(time(0, 0), "00:00");
        assert_eq!(time(72_999, 275_000), "01:12");
        assert_eq!(time(72_000, 3_600_000), "0:01:12");
        assert_eq!(time(36_061_000, 0), "10:01:01");
        assert_eq!(time(-5, 1000), "00:00");
    }
}
