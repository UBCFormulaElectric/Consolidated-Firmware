use std::{
    io,
    path::PathBuf,
    process
};

use pico_args::Arguments;

mod decoder;

use decoder::Decoder;
use format::Record;
use cli::{
    parse_args,
    Cli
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

fn parse_decoder_args() -> Cli<Args> {
    parse_args(HELP, |a| {
        Ok(Args {    
            indir: a.value_from_str(["-i", "--indir"])?,
            outdir: a.value_from_str(["-o", "--outdir"])?,
        })
    })
}

fn run(args: &Args) -> io::Result<()> {
    let _ = args;
}

fn main() -> ExitCode {
    let args = match parse_decoder_args() {
        Cli::Run(a) => a,
        Cli::Exit(code) => return code,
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
