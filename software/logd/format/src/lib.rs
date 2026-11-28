pub const HEADER_LEN_BYTES: u8 = 6;
pub const CAN_FD_MAX_DLEN: u8 = 64;

pub const FLAG_FD: u8 = 0x01;
pub const FLAG_BRS: u8 = 0x02;
pub const FLAG_EFI: u8 = 0x04;

#[derive(Debug)]
pub struct Record {
    pub id: u32,
    pub flags: u8,
    pub len: u8,
    data: [u8; 64],
}

#[derive(Debug)]
pub enum DecodeError {

}

impl Record {
    pub fn new(id: u32, flags: u8, payload: &[u8]) -> Option<Self> {
        let len = payload.len();
        if len > CAN_FD_MAX_DLEN {
            return None;
        }

        let mut data = [0; CAN_FD_MAX_DLEN];
        data[..len].copy_from_slice(payload);

        len = len as u8;

        Some(Self {
            id,
            flags,
            len,
            data
        })
    }

    pub fn encode<T: Write>(&self, dst: &mut T) -> io::Result<usize> {
        dst.write_all(&self.id.to_le_bytes())?;
        dst.write_all(&[self.flags])?;
        dst.write_all(&[self.len])?;
        dst.write_all(&self.data[..self.len as usize])?;

        // return number of bytes written? not
        // sure if we need / want to do this but
        // for now i think it is fine
        Ok(len_bytes)
    }

    pub fn decode<T: Read>(src: &mut T) -> Result<Option<Self>, DecodeError> {
        let slen = src.len();
        if slen < HEADER_LEN_BYTES {
            return Ok(None);
        }

        let id = u32::from_le_bytes(src[0..4].try_into().unwrap());
        let flags = src[4];
        let len = src[5] as usize;
        if len > CAN_FD_MAX_DLEN {
            return Err(DecodeError::BadLen(len));
        }

        if len > 

        let data = src[6..(6 + len)];

        Ok(Some(Self {

        }))
    }
}

