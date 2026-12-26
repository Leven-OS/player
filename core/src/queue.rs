// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later

pub struct Queue {
    files: Vec<String>,
    order: Vec<usize>,
    spot: usize,
    random: bool,
    seed: u64,
    recurrence: u8,
}

pub fn new_queue() -> Box<Queue> {
    Box::new(Queue { files: vec![], order: vec![], spot: 0, random: false, seed: 1, recurrence: 0 })
}

impl Queue {
    pub fn apply(&mut self, files: Vec<String>, current: &str) {
        let index = files.iter().position(|s| s == current).unwrap_or(0);
        self.files = files;
        self.align(index);
    }

    fn align(&mut self, index: usize) {
        self.order = (0..self.files.len()).collect();
        self.spot = index;
        if self.random && !self.order.is_empty() {
            self.order.swap(0, index);
            self.spot = 0;
            for i in (2..self.order.len()).rev() {
                let j = 1 + (self.random_number() % i as u64) as usize;
                self.order.swap(i, j);
            }
        }
    }

    // xorshift64 is enough for shuffling, no library needed
    fn random_number(&mut self) -> u64 {
        self.seed ^= self.seed << 13;
        self.seed ^= self.seed >> 7;
        self.seed ^= self.seed << 17;
        self.seed
    }

    pub fn count(&self) -> usize {
        self.files.len()
    }

    pub fn file(&self, index: usize) -> String {
        self.files.get(index).cloned().unwrap_or_default()
    }

    pub fn current(&self) -> i32 {
        self.order.get(self.spot).map_or(-1, |&i| i as i32)
    }

    pub fn go_over(&mut self, index: usize) -> bool {
        match self.order.iter().position(|&i| i == index) {
            Some(spot) => {
                self.spot = spot;
                true
            }
            None => false,
        }
    }

    pub fn following(&mut self, sam: bool) -> i32 {
        if sam && self.recurrence == 2 {
            return self.current();
        }
        if !self.has_following() {
            return -1;
        }
        self.spot = (self.spot + 1) % self.order.len();
        self.current()
    }

    pub fn previous(&mut self) -> i32 {
        if !self.has_previous() {
            return -1;
        }
        self.spot = (self.spot + self.order.len() - 1) % self.order.len();
        self.current()
    }

    pub fn has_following(&self) -> bool {
        self.spot + 1 < self.order.len() || (self.recurrence == 1 && !self.order.is_empty())
    }

    pub fn has_previous(&self) -> bool {
        !self.order.is_empty() && (self.spot > 0 || self.recurrence == 1)
    }

    pub fn set_random(&mut self, yes: bool, seed: u64) {
        self.random = yes;
        self.seed = seed.max(1);
        let index = self.current().max(0) as usize;
        self.align(index);
    }

    pub fn random(&self) -> bool {
        self.random
    }

    pub fn set_recurrence(&mut self, how: u8) {
        self.recurrence = how.min(2);
    }

    pub fn recurrence(&self) -> u8 {
        self.recurrence
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn queue(n: usize, current: &str) -> Box<Queue> {
        let mut f = new_queue();
        f.apply((0..n).map(|i| i.to_string()).collect(), current);
        f
    }

    #[test]
    fn following_and_previous_end_at_edge() {
        let mut f = queue(3, "1");
        assert_eq!((f.current(), f.following(false), f.following(false)), (1, 2, -1));
        assert!(!f.has_following());
        assert_eq!((f.previous(), f.previous(), f.previous()), (1, 0, -1));
    }

    #[test]
    fn blank_queue_survives() {
        let mut f = new_queue();
        f.set_recurrence(1);
        f.set_random(true, 0);
        assert_eq!((f.current(), f.following(true), f.previous()), (-1, -1, -1));
        assert!(!f.go_over(0));
        assert_eq!(f.file(5), "");
    }

    #[test]
    fn recurrence() {
        let mut f = queue(2, "1");
        f.set_recurrence(1);
        assert_eq!((f.following(true), f.previous()), (0, 1));
        f.set_recurrence(2);
        assert_eq!(f.following(true), 1);
        // Next moves on even when repeating one
        assert_eq!((f.previous(), f.following(false)), (0, 1));
    }

    #[test]
    fn random_plays_everything_exactly_once() {
        let mut f = queue(50, "7");
        f.set_random(true, 12345);
        let mut played = vec![f.current()];
        assert_eq!(played[0], 7);
        while f.has_following() {
            played.push(f.following(true));
        }
        assert_ne!(played, { let mut s = played.clone(); s.sort(); s });
        played.sort();
        assert_eq!(played, (0..50).collect::<Vec<i32>>());
    }

    #[test]
    fn turning_random_off_stays_on_file() {
        let mut f = queue(10, "4");
        f.set_random(true, 9);
        let ted = f.following(false);
        f.set_random(false, 0);
        assert_eq!(f.current(), ted);
        assert_eq!(f.following(false), if ted == 9 { -1 } else { ted + 1 });
    }

    #[test]
    fn go_to_chosen() {
        let mut f = queue(5, "0");
        assert!(f.go_over(3));
        assert_eq!(f.following(false), 4);
    }
}
