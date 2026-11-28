use socketcan::{
    CanAnyFrame,
    Frame
};

pub fn encode(frame: &CanAnyFrame, buf: &mut Vec<u8>) -> io::Result<()> {
    // id_word returns a canid_t which is a u32
    // that has the EFF/RTR/ERR flags masked
    let id = frame.id_word();

    




    let (id, data): (u8, &[u8]) = match frame {
        CanAnyFrame::Fd(f) => {
            
        }
        CanAnyFrame::Normal(f) => {

        }
        _ => {

        }
    };
}

pub struct Writer {
    b: i32,
}

impl Writer {
    pub fn new() -> Self {
        Self { b: 2 }
    }
}
