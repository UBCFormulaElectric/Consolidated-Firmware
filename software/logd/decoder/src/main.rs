use std::{
    io,
    path::PathBuf,
    process::ExitCode
};

use pico_args::Arguments;

mod decoder;

use decoder::Decoder;
use format::Record;
use cli::{
    parse_args,
    Parsed
};

const HELP: &str = "\
usage:
  decoder [OPTIONS] --indir PATH --outdir PATH
options:
  -h, --help            prints a help message
args:
  -i, --indir PATH      path to directory where logs are stored
  -o, --outdir PATH     path to directory where decoded logs will be written
";

struct Args {
    indir: PathBuf,
    outdir: PathBuf
}

fn run(args: &Args) -> io::Result<()> {
    let _ = args;
    Ok(())
}

fn main() -> ExitCode {
    let extract = |a: &mut Arguments| {
        Ok(Args {
            indir: a.value_from_str(["-i", "--indir"])?,
            outdir: a.value_from_str(["-o", "--outdir"])?,
        })
    };

    let args = match parse_args(HELP, extract) {
        Parsed::Args(a) => a,
        Parsed::Exit(code) => return code,
    };

    // todo: check if indir and outdir exist

    println!("{}", args.indir.display());
    println!("{}", args.outdir.display());

    if let Err(e) = run(&args) {
        eprintln!("error: {e}");
        return ExitCode::FAILURE;
    }

    ExitCode::SUCCESS
}
