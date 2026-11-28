use std::io;
use std::path;
use std::process;

use socketcan::{
    CanAnyFrame,
    EmbeddedFrame,
    Frame,
    CanFdSocket,
    Socket
};

// mod logger;
mod reader;
mod writer;
//
//use logger::{
//    encode,
//    Logger
//};
//
use reader::Reader;
use writer::Writer;

const HELP: &str = "\
usage:
  libd [OPTIONS] --iname STRING --outdir PATH
options:
  -h, --help            prints a help message
args:
  -i, --iname STRING    name of interface receiving CAN frames
  -o, --outdir PATH     path to directory where logs will be written
";

const SUCCESS: i32 = 0;
const FAILURE: i32 = 1;

struct Args {
    iname: String,
    outdir: path::PathBuf,
}

fn parse_args() -> Result<Args, pico_args::Error> {
    let mut pargs = pico_args::Arguments::from_env();

    // -h, --help has higher priority and is
    // handled separately before anything else
    if pargs.contains(["-h", "--help"]) {
        print!("{}", HELP);
        process::exit(SUCCESS);
    }

    let args = Args {
        iname: pargs.value_from_str(["-i", "--iname"])?,
        outdir: pargs.value_from_str(["-o", "--outdir"])?,
    };

    // fail when we get an unexpected number of
    // args, really this shouldn't ever happen 
    // in prod unless the service file is wrong
    let remaining = pargs.finish();
    if !remaining.is_empty() {
        eprintln!("error: unused arguments: {:?}", remaining);
        process::exit(FAILURE);
    }

    Ok(args)
}

fn run(args: &Args) -> io::Result<()> {
    let sock = CanFdSocket::open(&args.iname)?;

    let r = Reader::new();
    let w = Writer::new();

    loop {
        match sock.read_frame()? {
            CanAnyFrame::Fd(f) => {
                println!("FD frame:        id={:#x} data={:02x?}", f.raw_id(), f.data());
            }
            CanAnyFrame::Normal(f) => {
                println!("Classical frame: id={:#x} data={:02x?}", f.raw_id(), f.data());
            }
            _ => {
                eprintln!("Foreign frame");
            }
        }
    }

    Ok(())
}

fn main() {
    let args = parse_args()
        .unwrap_or_else(|e| {
            eprintln!("error: {}", e);
            process::exit(FAILURE);
        });

    // todo: check if interface is up?
    // todo: and if the outdir exists

    println!("{}", args.iname);
    println!("{}", args.outdir.display());

    run(&args).unwrap_or_else(|e| {
        eprintln!("error: {}", e);
        process::exit(FAILURE);
    });
}
