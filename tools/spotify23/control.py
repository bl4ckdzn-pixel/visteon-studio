#!/usr/bin/env python3
"""Adds a control pipe to librespot 0.8.0 (MIT) src/main.rs.

LIBRESPOT_CONTROL names a FIFO. One letter per order: p play or pause,
n next, b previous. Usage: control.py path/to/src/main.rs

Also lets the discovery server listen on IPv4 when the kernel has no IPv6, as
in the radio (3.0.35 answers "Address family not supported by protocol").
"""
import sys
path = sys.argv[1]
s = open(path).read()
loop = "    loop {\n        tokio::select! {\n            credentials = async {\n"
assert s.count(loop) == 1, "unexpected librespot source"
s = s.replace(loop, """    let (order_tx, mut orders) = tokio::sync::mpsc::unbounded_channel::<u8>();
    if let Ok(path) = env::var("LIBRESPOT_CONTROL") {
        std::thread::spawn(move || {
            use std::io::Read;
            // Read and write keeps the FIFO open when a writer leaves.
            match std::fs::OpenOptions::new().read(true).write(true).open(&path) {
                Ok(mut pipe) => {
                    let mut byte = [0u8; 1];
                    while pipe.read_exact(&mut byte).is_ok() {
                        if order_tx.send(byte[0]).is_err() {
                            break;
                        }
                    }
                }
                Err(e) => error!("control pipe {path}: {e}"),
            }
        });
    }

    loop {
        tokio::select! {
            Some(order) = orders.recv() => {
                if let Some(spirc) = spirc.as_ref() {
                    let sent = match order {
                        b'p' => spirc.play_pause(),
                        b'n' => spirc.next(),
                        b'b' => spirc.prev(),
                        _ => Ok(()),
                    };
                    if let Err(e) = sent {
                        warn!("control order failed: {e}");
                    }
                }
            },
            credentials = async {
""")
open(path, "w").write(s)

from pathlib import Path
server = Path(path).resolve().parent.parent / "discovery/src/server.rs"
s = server.read_text()
bind = "match TcpListener::bind(address) {"
assert s.count(bind) == 1, "unexpected librespot discovery source"
s = s.replace(bind, """match TcpListener::bind(address).or_else(|_| {
            TcpListener::bind(SocketAddr::new(std::net::Ipv4Addr::UNSPECIFIED.into(), *port))
        }) {""")
server.write_text(s)
