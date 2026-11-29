use std::{
    io,
    fs::OpenOptions,
    path::PathBuf,
    process::ExitCode,
};

use socketcan::{
    CanAnyFrame,
    EmbeddedFrame,
    Frame,
    CanFdSocket,
    Socket
};

mod logger;

use logger::Logger;
use cli::{
    parse_args,
    Cli
};
use format::{
    Record,
    FLAG_FD,
    FLAG_EFI,
    FLAG_BRS
};

const HELP: &str = "\
usage:
  logd [OPTIONS] --iname STRING --outdir PATH
options:
  -h, --help            prints a help message
args:
  -i, --iname STRING    name of interface receiving CAN frames
  -o, --outdir PATH     path to directory where logs will be written
";

struct Args {
    iname: String,
    outdir: PathBuf,
}

fn parse_logger_args() -> Cli<Args> {
    parse_args(HELP, |a| {
        Ok(Args {
            iname: a.value_from_str(["-i", "--iname"])?,
            outdir: a.value_from_str(["-o", "--outdir"])?,
        })
    })
}

fn run(args: &Args) -> io::Result<()> {
    let sock = CanFdSocket::open(&args.iname)?;

    let f = OpenOptions::new()
        .create(true)
        .append(true)
        .open(&args.outdir.join("test.log"))?;

    let mut logger = Logger::new(f);

    loop {
        let r = match sock.read_frame()? {
            CanAnyFrame::Fd(f) => {
                println!("FD frame:        id={:#x} data={:02x?}", f.raw_id(), f.data());
                let mut flags = FLAG_FD;
                if f.is_brs() {
                    flags |= FLAG_BRS;
                }
                if f.is_esi() {
                    flags |= FLAG_EFI;
                }
                Record::new(f.id_word(), flags, f.data()).unwrap()
            },
            CanAnyFrame::Normal(f) => {
                println!("Classical frame: id={:#x} data={:02x?}", f.raw_id(), f.data());
                Record::new(f.id_word(), 0, f.data()).unwrap()
            },
            _ => {
                eprintln!("Foreign frame");
                Record::new(0, 0, &[0]).unwrap()
            },
        };

        logger.log(&r)?;
    }

    Ok(())
}

fn main() -> ExitCode {
    let args = match parse_logger_args() {
        Cli::Run(a) => a,
        Cli::Exit(code) => return code,
    };

    // todo: check if interface is up?
    // todo: and if the outdir exists

    println!("{}", args.iname);
    println!("{}", args.outdir.display());

    if let Err(e) = run(&args) {
        eprintln!("error: {e}");
        return ExitCode::FAILURE;
    }

    ExitCode::SUCCESS
}
