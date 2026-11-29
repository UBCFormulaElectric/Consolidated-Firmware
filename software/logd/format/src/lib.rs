use std::io::{
    self,
    BufRead,
    Write
};

pub const HEADER_LEN_BYTES: usize = 6;
pub const CAN_FD_MAX_DLEN: usize = 64;
pub const RECORD_MAX_LEN: usize = HEADER_LEN_BYTES + CAN_FD_MAX_DLEN;

pub const FLAG_FD: u8 = 0x01;
pub const FLAG_BRS: u8 = 0x02;
pub const FLAG_EFI: u8 = 0x04;

#[derive(Debug)]
pub enum DecodeError {
    BadLen(usize),
    Io(io::Error),
    Truncated
}

impl From<io::Error> for DecodeError {
    fn from(e: io::Error) -> Self {
        if e.kind() == io::ErrorKind::UnexpectedEof {
            DecodeError::Truncated
        } else {
            DecodeError::Io(e)
        }
    }
}

#[derive(Debug)]
pub struct Record {
    pub id: u32,
    pub flags: u8,
    pub len: usize,
    data: [u8; 64],
}

impl Record {
    pub fn new(id: u32, flags: u8, payload: &[u8]) -> Option<Self> {
        let len = payload.len();
        if len > CAN_FD_MAX_DLEN {
            return None;
        }

        let mut data = [0u8; CAN_FD_MAX_DLEN];
        data[..len].copy_from_slice(payload);

        Some(Self {
            id,
            flags,
            len,
            data
        })
    }

    pub fn encode<T: Write>(&self, dst: &mut T) -> io::Result<()> {
        dst.write_all(&self.id.to_le_bytes())?;
        dst.write_all(&[self.flags])?;
        dst.write_all(&[self.len as u8])?;
        dst.write_all(&self.data[..self.len])?;
        Ok(())
    }

    pub fn decode<T: BufRead>(src: &mut T) -> Result<Option<Self>, DecodeError> {
        if src.fill_buf()?.is_empty() {
            return Ok(None);
        }

        let mut hdr = [0u8; HEADER_LEN_BYTES];
        src.read_exact(&mut hdr)?;

        let id = u32::from_le_bytes(hdr[0..4].try_into().unwrap());
        let flags = hdr[4];
        let len = hdr[5] as usize;
        if len > CAN_FD_MAX_DLEN {
            return Err(DecodeError::BadLen(len));
        }

        let mut data = [0u8; CAN_FD_MAX_DLEN];
        src.read_exact(&mut data)?;

        Ok(Some(Self {
            id,
            flags,
            len,
            data
        }))
    }

    pub fn is_fd(&self) -> bool {
        self.flags & FLAG_FD != 0
    }

    pub fn is_brs(&self) -> bool {
        self.flags & FLAG_BRS != 0
    }

    pub fn is_efi(&self) -> bool {
        self.flags & FLAG_EFI != 0
    }
}
