use pico_args::Arguments;
use thiserror::Error;

#[derive(Error, Debug)]
pub enum CliError {
    #[error("unused args: {0:?}")]
    UnusedArgs(Vec<OsString>),
    #[error(transparent)]
    Parse(#[from] pico_args::Error)
}

#[derive(Debug)]
pub enum Parsed<T> {
    Args(T),
    Help
}

pub fn parse_with<T, F>(extract: F) -> Result<Parsed, CliError>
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
