use std::{
    fs::{
        File,
        OpenOptions
    },
    io::{
        self,
        BufWriter,
        Write
    },
    path::PathBuf
};

use format::Record;

pub struct Logger {
    dst: BufWriter<File>
}

impl Logger {
    pub fn new(path: &PathBuf) -> io::Result<Self> {
        let f = OpenOptions::new()
            .create(true)
            .append(true)
            .open(path)?;
        // todo: do we want a bigger buffer size
        // than the default (8 KiB)?
        let dst = BufWriter::new(f);
        Ok(Self{ dst })
    }

    pub fn log(&mut self, r: &Record) -> io::Result<()> {
        r.encode(&mut self.dst)
    }

    pub fn flush(&mut self) -> io::Result<()> {
        self.dst.flush()
    }
}
