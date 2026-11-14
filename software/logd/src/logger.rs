use std::time::Instant;
use std::io;

use socketcan::{
    CanFdFrame,
    Frame,
    EmbeddedFrame,
    StandardId
};

const RECORD_SIZE: usize = 12;
const MAX_BUF_SIZE: usize = 128 * 1024;

// todo: maybe we can define a structure
// that holds the encoding information so
// that it dosent need to be managed by
// these extend_from_slice things

pub fn encode(frame: &CanAnyFrame, buf: &mut Vec<u8>) {
    let (id, flags, &data) = match frame {
        Fd(f) => ,
        Normal(f) => ,
        _ => ,
    };

    let mut data = [0u8; 8];
    let src = frame.data();
    let n = src.len().min(8);
    data[..n].clone_from_slice(&src[..n]);

    buf.extend_from_slice(&frame.id_word().to_le_bytes()); // 4 bytes
    buf.extend_from_slice(&data);                          // 8 bytes
}

#[cfg(test)]
mod encode_tests {
    use super::*;

    #[test]
    fn test_encode_basic() {
        let mut buf = Vec::new();
        let id = StandardId::new(0x123).unwrap();
        let frame = CanFrame::new(id, &[1, 2, 3, 4, 5, 6, 7, 8]).unwrap();
        encode(&frame, &mut buf);

        let cmp = vec![
            0x23, 0x01, 0x00, 0x00, 
            1, 2, 3, 4, 5, 6, 7, 8
        ];
        assert_eq!(buf.len(), 12);
        assert_eq!(buf, cmp);
    }

    #[test]
    fn test_encode_pad_short_frame() {
        let mut buf = Vec::new();
        let id = StandardId::new(0x345).unwrap();
        let frame = CanFrame::new(id, &[0xaa, 0xbb]).unwrap();
        encode(&frame, &mut buf);

        let cmp = vec![
            0x45, 0x03, 0x00, 0x00,
            0xaa, 0xbb, 0, 0, 0, 0, 0, 0
        ];
        assert_eq!(buf.len(), 12);
        assert_eq!(buf, cmp);
    }
}

pub struct Logger {
    file: std::fs::File,
    buf: Vec<u8>,
    last_flush: Instant,
    last_sync: Instant,
}

impl Logger {
    fn new(file: File) -> Self {
        let now = Instant::now();
        Self {
            file,
            buf: Vec::new(),
            last_flush: now,
            last_sync: now,
        }
    }

    fn push(&mut self, frame: &CanFrame) -> io::Result<()> {
        encode(frame, &mut self.buf);
        if self.buf.len() + RECORD_SIZE > MAX_BUF_SIZE {
            self.flush()?;
        }
        Ok(())
    }

    fn flush(&mut self) -> io::Result<()> {
        self.file.write_all(&self.buf)?;
        self.buf.clear();
        self.last_flush = Instant::now();
        Ok(())
    }

    fn sync(&mut self) -> io::Result<()> {
        self.file.sync_data()?;
        self.last_sync = Instant::now();
        Ok(())
    }
}


#[cfg(test)]
mod logger_tests {
    use super::*;


}

