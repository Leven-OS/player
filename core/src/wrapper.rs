// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later

use lofty::file::TaggedFileExt;
use lofty::picture::PictureType;
use std::fs;
use std::path::Path;

const NAMES: &[&str] = &["cover", "folder", "front", "album", "wrapper"];
const MOST: u64 = 20 << 20;

pub fn wrapper(file: &str) -> Vec<u8> {
    // The library reads foreign data, its panic must not crash the app
    let from_tags = std::panic::catch_unwind(|| from_tags(file)).ok().flatten();
    from_tags.or_else(|| from_folder(file)).unwrap_or_default()
}

fn from_tags(file: &str) -> Option<Vec<u8>> {
    let markers = lofty::read_from_path(file).ok()?;
    let mut pictures = markers.tags().iter().flat_map(|z| z.pictures());
    let first = pictures.clone().next();
    let picture = pictures.find(|o| o.pic_type() == PictureType::CoverFront).or(first)?;
    Some(picture.data().to_vec())
}

fn from_folder(file: &str) -> Option<Vec<u8>> {
    fs::read_dir(Path::new(file).parent()?).ok()?.flatten().map(|p| p.path()).find_map(|p| {
        let name = p.file_stem()?.to_str()?.to_lowercase();
        let suffix = p.extension()?.to_str()?.to_lowercase();
        let matches = NAMES.contains(&name.as_str()) && ["jpg", "jpeg", "png", "webp"].contains(&suffix.as_str());
        (matches && p.metadata().ok()?.len() <= MOST).then(|| fs::read(&p).ok())?
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn picture_beside_file() {
        let folder = std::env::temp_dir().join(format!("prehravac-obal-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let song = folder.join("a.mp3");
        fs::write(&song, "tohle není mp3").unwrap();
        assert!(wrapper(song.to_str().unwrap()).is_empty());
        fs::write(folder.join("Cover.JPG"), "picture").unwrap();
        assert_eq!(wrapper(song.to_str().unwrap()), b"picture");
        assert!(wrapper("/neni/tu.mp3").is_empty());
        fs::remove_dir_all(folder).unwrap();
    }
}
