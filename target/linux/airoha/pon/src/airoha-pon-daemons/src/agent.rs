// SPDX-License-Identifier: GPL-2.0-only

use std::env;
use std::io::{self, Read, Write};
use std::os::unix::net::UnixStream;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

use crate::config::PonConfig;
use crate::{oam, omci};

const VERSION: &str = env!("CARGO_PKG_VERSION");
const PROJECT_URL: &str =
    "https://github.com/pbs05/openwrt-pon-userspace/tree/main/airoha-pon-daemons";

enum Protocol {
    Omci,
    Oam,
}

fn protocol_for_mode(mode: &str) -> Protocol {
    if mode.starts_with("epon-") {
        Protocol::Oam
    } else {
        Protocol::Omci
    }
}

fn control_socket(line: &str) -> PathBuf {
    PathBuf::from(format!("/ram/airoha-pond.{line}.sock"))
}

fn run_line(config_path: &Path, line_name: &str, socket: &Path, check: bool) -> io::Result<()> {
    let config = PonConfig::load(config_path)?;
    let line = config.section(line_name, "xpon")?;
    let mode = line.option("mode").unwrap_or("");

    match protocol_for_mode(mode) {
        Protocol::Omci => {
            let section = config.linked_section("omci", line_name)?;
            let interface = required_option(section, "device")?;
            let identity = omci::IdentityConfig::from_section(section);
            println!(
                "PON agent selected OMCI: line={} interface={} mode={}",
                line_name,
                interface,
                display_mode(mode)
            );
            if check {
                println!("OMCC version: 0x{:02x}", identity.omcc_version);
                return Ok(());
            }
            omci::run_agent(interface, identity, socket)
        }
        Protocol::Oam => {
            let section = config.linked_section("oam", line_name)?;
            let interface = required_option(section, "device")?;
            let oam_config = oam::OamConfig::from_section(section)?;
            println!(
                "PON agent selected OAM: line={} interface={} mode={}",
                line_name,
                interface,
                display_mode(mode)
            );
            if check {
                return Ok(());
            }
            oam::run_agent(interface, oam_config, socket)
        }
    }
}

fn required_option<'a>(section: &'a crate::config::Section, name: &str) -> io::Result<&'a str> {
    section.option(name).ok_or_else(|| {
        io::Error::new(
            io::ErrorKind::InvalidData,
            format!(
                "UCI {} section '{}' has no {name} option",
                section.kind, section.name
            ),
        )
    })
}

fn display_mode(mode: &str) -> &str {
    if mode.is_empty() {
        "driver-default"
    } else {
        mode
    }
}

fn print_help(program: &str) {
    println!("{program} {VERSION}\n{PROJECT_URL}\n");
    println!("Usage: {program} [check|status|datapath|events] --line NAME [--config PATH] [--socket PATH] [--after SEQUENCE]");
}

fn print_version(program: &str) {
    println!("{program} {VERSION}\n{PROJECT_URL}");
}

fn run_control(socket: &Path, request: &str) -> io::Result<()> {
    let mut stream = UnixStream::connect(socket)?;
    writeln!(stream, "{request}")?;
    stream.shutdown(std::net::Shutdown::Write)?;

    let mut output = io::stdout().lock();
    let mut buffer = [0u8; 4096];
    loop {
        let length = stream.read(&mut buffer)?;
        if length == 0 {
            return Ok(());
        }
        output.write_all(&buffer[..length])?;
    }
}

fn execute(arguments: &[String]) -> io::Result<()> {
    let invalid = || io::Error::new(io::ErrorKind::InvalidInput, "invalid arguments, see --help");
    let mut args = arguments.iter().map(String::as_str).peekable();
    let command = match args.peek() {
        Some(&("status" | "events" | "datapath" | "check")) => args.next().unwrap(),
        _ => "run",
    };
    let mut line = None;
    let mut config = None;
    let mut socket = None;
    let mut after = 0u64;
    while let Some(flag) = args.next() {
        let value = args.next().ok_or_else(invalid)?;
        match flag {
            "--line" => line = Some(value),
            "--config" => config = Some(Path::new(value)),
            "--socket" => socket = Some(PathBuf::from(value)),
            "--after" if command == "events" => after = value.parse().map_err(|_| invalid())?,
            _ => return Err(invalid()),
        }
    }
    let line = line.ok_or_else(invalid)?;
    if line.is_empty() || line.contains('/') {
        return Err(invalid());
    }
    let socket = socket.unwrap_or_else(|| control_socket(line));
    let config = config.unwrap_or_else(|| {
        let flash = Path::new("/flash/rw/pon.conf");
        if flash.exists() {
            flash
        } else {
            Path::new("/etc/config/pon")
        }
    });
    match command {
        "status" => run_control(&socket, "STATUS 1"),
        "datapath" => run_control(&socket, "DATAPATH 1"),
        "events" => run_control(&socket, &format!("EVENTS 1 {after}")),
        _ => run_line(config, line, &socket, command == "check"),
    }
}

pub fn run() -> ExitCode {
    let mut arguments = env::args();
    let program = arguments
        .next()
        .and_then(|path| {
            Path::new(&path)
                .file_name()
                .map(|name| name.to_string_lossy().into_owned())
        })
        .unwrap_or_else(|| "airoha-pond".to_owned());
    let program = if program == "pondctl" {
        "pondctl"
    } else {
        "airoha-pond"
    };
    let arguments = arguments.collect::<Vec<_>>();

    if arguments.is_empty()
        || matches!(arguments.as_slice(), [arg] if matches!(arg.as_str(), "help" | "--help" | "-h"))
    {
        print_help(program);
        return ExitCode::SUCCESS;
    }
    if matches!(arguments.as_slice(), [arg] if matches!(arg.as_str(), "--version" | "-V")) {
        print_version(program);
        return ExitCode::SUCCESS;
    }

    let result = execute(&arguments);

    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            eprintln!("{error}");
            ExitCode::FAILURE
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn selects_oam_for_epon_modes() {
        assert!(matches!(protocol_for_mode("epon-1g"), Protocol::Oam));
        assert!(matches!(protocol_for_mode("epon-10g-1g"), Protocol::Oam));
        assert!(matches!(protocol_for_mode("epon-10g-10g"), Protocol::Oam));
    }

    #[test]
    fn selects_omci_for_xgpon_and_driver_default() {
        assert!(matches!(protocol_for_mode("xgpon"), Protocol::Omci));
        assert!(matches!(protocol_for_mode(""), Protocol::Omci));
    }
}
