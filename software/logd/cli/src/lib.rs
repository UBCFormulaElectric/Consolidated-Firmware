use std::{
    ffi::OsString,
    process::ExitCode
};


use pico_args::Arguments;
use thiserror::Error;

#[derive(Error, Debug)]
enum CliError {
    #[error("unused args: {0:?}")]
    UnusedArgs(Vec<OsString>),
    #[error(transparent)]
    Parse(#[from] pico_args::Error)
}

#[derive(Debug)]
enum Parsed<T> {
    Args(T),
    Help
}

fn parse_with<T, F>(extract: F) -> Result<Parsed<T>, CliError>
    where F: FnOnce(&mut Arguments) -> Result<T, pico_args::Error>
{
    let mut pargs = Arguments::from_env();

    // -h, --help has higher priority and is
    // handled separately before anything else
    if pargs.contains(["-h", "--help"]) {
        return Ok(Parsed::Help);
    }

    let args = extract(&mut pargs)?;

    // fail when we get an unexpected number of
    // args, really this shouldn't ever happen 
    // in prod unless the service file is wrong
    let remaining = pargs.finish();
    if !remaining.is_empty() {
        return Err(CliError::UnusedArgs(remaining));
    }

    Ok(Parsed::Args(args))
}

#[derive(Debug)]
pub enum Cli<T> {
    Run(T),
    Exit(ExitCode)
}

pub fn parse_args<T, F>(help: &str, extract: F) -> Cli<T>
    where F: FnOnce(&mut Arguments) -> Result<T, pico_args::Error>
{
    match parse_with(extract) {
        Ok(Parsed::Args(a)) => Cli::Run(a),
        Ok(Parsed::Help) => {
            print!("{help}");
            Cli::Exit(ExitCode::SUCCESS)
        },
        Err(e) => {
            eprintln!("error: {e}");
            Cli::Exit(ExitCode::FAILURE)
        },
    }
}
