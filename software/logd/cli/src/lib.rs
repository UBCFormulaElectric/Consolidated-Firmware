use std::process::ExitCode;

use pico_args::Arguments;

#[derive(Debug)]
pub enum Parsed<T> {
    Args(T),
    Exit(ExitCode)
}

pub fn parse_args<T, F>(help: &str, extract: F) -> Parsed<T>
    where F: FnOnce(&mut Arguments) -> Result<T, pico_args::Error>
{
    let mut pargs = Arguments::from_env();

    // -h, --help has higher priority and is
    // handled separately before anything else
    if pargs.contains(["-h", "--help"]) {
        print!("{help}");
        return Parsed::Exit(ExitCode::SUCCESS);
    }

    let args = match extract(&mut pargs) {
        Ok(a) => a,
        Err(e) => {
            eprintln!("error: {e}");
            return Parsed::Exit(ExitCode::FAILURE);
        }
    };

    // fail when we get an unexpected number of
    // args, really this shouldn't ever happen 
    // in prod unless the service file is wrong
    let remaining = pargs.finish();
    if !remaining.is_empty() {
        eprintln!("error: unused arguments: {remaining:?}");
        return Parsed::Exit(ExitCode::FAILURE);
    }

    Parsed::Args(args)
}
