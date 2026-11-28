use std::{
    io,
    path::PathBuf,
    process
};

use pico_args::Arguments;

mod decoder;

use decoder::Decoder;
use format::Record;

const HELP: &str = "\
usage:
  decoder [OPTIONS] --indir PATH --outdir PATH
options:
  -h, --help            prints a help message
args:
  -i, --indir PATH      path to directory where logs are stored
  -o, --outdir PATH     path to directory where decoded logs will be written
";

const SUCCESS: i32 = 0;
const FAILURE: i32 = 1;

struct Args {
    indir: PathBuf,
    outdir: PathBuf
}

fn parse_args() -> Result<Args, pico_args::Error> {
    let mut pargs = Arguments::from_env();

    // -h, --help has higher priority and is
    // handled separately before anything else
    if pargs.contains(["-h", "--help"]) {
        print!("{}", HELP);
        exit(SUCCESS);
    }

    let args = Args
}

fn main() {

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

    let mut logger = Logger::new(&args.outdir.join("test.log"))?;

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
            }
            CanAnyFrame::Normal(f) => {
                println!("Classical frame: id={:#x} data={:02x?}", f.raw_id(), f.data());
                Record::new(f.id_word(), 0, f.data()).unwrap()
            }
            _ => {
                eprintln!("Foreign frame");
                Record::new(0, 0, &[0]).unwrap()
            }
        };

        logger.log(&r)?;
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
