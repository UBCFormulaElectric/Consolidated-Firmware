use std::io::{
    self,
    Write
};

use format::{
    Record,
    RECORD_MAX_LEN
};

const DEFAULT_MAX: usize = 64 * 1024;

pub struct Logger<W: Write> {
    dst: W,
    buf: Vec<u8>,
    max_bytes: usize,
}

impl<W: Write> Logger<W> {
    pub fn new(dst: W) -> Self {
        Self::with_threshold(dst, DEFAULT_MAX)
    }

    pub fn with_threshold(dst: W, max_bytes: usize) -> Self {
        Self {
            dst,
            buf: Vec::with_capacity(max_bytes + RECORD_MAX_LEN),
            max_bytes
        }
    }

    pub fn log(&mut self, r: &Record) -> io::Result<()> {
        r.encode(&mut self.buf)?;
        if self.buf.len() >= self.max_bytes {
            self.flush()?;
        }
        Ok(())
    }

    pub fn flush(&mut self) -> io::Result<()> {
        self.dst.write_all(&self.buf)?;
        self.buf.clear();
        self.dst.flush()
    }
}
