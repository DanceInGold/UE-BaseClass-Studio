//! WebSocket zum Plugin, aus Rust statt aus der WebView geöffnet.
//!
//! Unter Windows läuft die Oberfläche in WebView2 (Chromium). Neuere Versionen behandeln eine
//! Verbindung von `http://tauri.localhost` nach `ws://127.0.0.1` als Zugriff auf das lokale Netz
//! (Local Network Access) und blockieren sie oder warten auf eine Erlaubnis, die nie kommt. macOS
//! (WebKit) kennt das nicht. Aus Rust gibt es diese Sperre auf keinem System, und Fehler kommen mit
//! ihrem echten Grund zurück (abgelehnt, Zeitüberschreitung, Handshake vom Editor abgelehnt).

use crate::diag;
use futures_util::{SinkExt, StreamExt};
use serde::Serialize;
use std::collections::HashMap;
use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;
use tauri::ipc::Channel;
use tauri::State;
use tokio::sync::mpsc;
use tokio_tungstenite::tungstenite::{self, Message};

const CONNECT_TIMEOUT: Duration = Duration::from_secs(5);

/// Was die Oberfläche über den Socket erfährt. Gleicht den Ereignissen eines Browser-WebSockets.
#[derive(Clone, Serialize, Debug, PartialEq)]
#[serde(tag = "type", rename_all = "camelCase")]
pub enum SocketEvent {
    Open,
    Message { data: String },
    Error { message: String },
    Close { reason: String },
}

/// Offene Sockets: Nummer → Warteschlange für ausgehende Nachrichten. Fällt der Sender weg, schließt der Socket.
#[derive(Default)]
pub struct Sockets {
    next: AtomicU32,
    senders: Mutex<HashMap<u32, mpsc::UnboundedSender<Message>>>,
}

impl Sockets {
    fn remove(&self, id: u32) -> Option<mpsc::UnboundedSender<Message>> {
        self.senders.lock().ok()?.remove(&id)
    }
}

/// Verständlicher Text zu einem Fehler beim Verbinden.
pub fn describe_connect_error(port: u16, err: &tungstenite::Error) -> String {
    match err {
        tungstenite::Error::Io(e) if e.kind() == std::io::ErrorKind::ConnectionRefused => {
            format!("127.0.0.1:{} lehnt ab, dort lauscht kein Editor. Läuft der Editor noch, und ist es der Port aus der session.json?", port)
        }
        tungstenite::Error::Io(e) => format!("127.0.0.1:{} ist nicht erreichbar: {}", port, e),
        tungstenite::Error::Http(response) => format!(
            "Der Editor auf Port {} hat die Verbindung abgelehnt (HTTP {}). Der Grund steht im Output Log unter LogBaseClassStudio.",
            port,
            response.status()
        ),
        other => format!("Verbindung zu 127.0.0.1:{} fehlgeschlagen: {}", port, other),
    }
}

/// Öffnet `ws://127.0.0.1:<port>`. Liefert sofort eine Nummer, alles Weitere kommt über `on_event`.
#[tauri::command]
pub fn bridge_open(sockets: State<'_, Arc<Sockets>>, port: u16, on_event: Channel<SocketEvent>) -> u32 {
    let id = sockets.next.fetch_add(1, Ordering::Relaxed) + 1;
    let (tx, mut rx) = mpsc::unbounded_channel::<Message>();
    if let Ok(mut map) = sockets.senders.lock() {
        map.insert(id, tx);
    }
    let sockets = Arc::clone(&sockets);
    tauri::async_runtime::spawn(async move {
        let url = format!("ws://127.0.0.1:{}", port);
        diag::log(&format!("Socket {}: verbinde mit {}", id, url));
        let connected = tokio::time::timeout(CONNECT_TIMEOUT, tokio_tungstenite::connect_async(url.as_str())).await;
        let stream = match connected {
            Ok(Ok((stream, _))) => stream,
            Ok(Err(e)) => {
                let message = describe_connect_error(port, &e);
                diag::log(&format!("Socket {}: {} ({:?})", id, message, e));
                let _ = on_event.send(SocketEvent::Error { message: message.clone() });
                let _ = on_event.send(SocketEvent::Close { reason: message });
                sockets.remove(id);
                return;
            }
            Err(_) => {
                let message = format!("127.0.0.1:{} antwortet nicht innerhalb von {} Sekunden.", port, CONNECT_TIMEOUT.as_secs());
                diag::log(&format!("Socket {}: {}", id, message));
                let _ = on_event.send(SocketEvent::Error { message: message.clone() });
                let _ = on_event.send(SocketEvent::Close { reason: message });
                sockets.remove(id);
                return;
            }
        };
        diag::log(&format!("Socket {}: verbunden mit {}", id, url));
        let _ = on_event.send(SocketEvent::Open);

        let (mut write, mut read) = stream.split();
        let reason = loop {
            tokio::select! {
                outgoing = rx.recv() => match outgoing {
                    Some(msg) => {
                        if let Err(e) = write.send(msg).await {
                            break format!("Senden fehlgeschlagen: {}", e);
                        }
                    }
                    None => {
                        let _ = write.send(Message::Close(None)).await;
                        break "Von der App geschlossen.".to_string();
                    }
                },
                incoming = read.next() => match incoming {
                    Some(Ok(Message::Text(text))) => {
                        let _ = on_event.send(SocketEvent::Message { data: text.to_string() });
                    }
                    // Der Server von Unreal schickt Binär-Frames mit UTF-8 darin.
                    Some(Ok(Message::Binary(bytes))) => {
                        let _ = on_event.send(SocketEvent::Message { data: String::from_utf8_lossy(&bytes).into_owned() });
                    }
                    Some(Ok(Message::Close(_))) | None => break "Vom Editor geschlossen.".to_string(),
                    Some(Ok(_)) => {}
                    Some(Err(e)) => break format!("Verbindung abgebrochen: {}", e),
                },
            }
        };
        diag::log(&format!("Socket {}: geschlossen ({})", id, reason));
        sockets.remove(id);
        let _ = on_event.send(SocketEvent::Close { reason });
    });
    id
}

#[tauri::command]
pub fn bridge_send(sockets: State<'_, Arc<Sockets>>, id: u32, data: String) -> Result<(), String> {
    let map = sockets.senders.lock().map_err(|e| e.to_string())?;
    let tx = map.get(&id).ok_or_else(|| "Die Verbindung zum Editor ist geschlossen.".to_string())?;
    tx.send(Message::text(data)).map_err(|_| "Die Verbindung zum Editor ist geschlossen.".to_string())
}

#[tauri::command]
pub fn bridge_close(sockets: State<'_, Arc<Sockets>>, id: u32) {
    // Ohne Sender endet die Schleife oben und schickt ein Close-Frame.
    sockets.remove(id);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn erklaert_abgelehnte_verbindung() {
        let err = tungstenite::Error::Io(std::io::Error::from(std::io::ErrorKind::ConnectionRefused));
        let text = describe_connect_error(38510, &err);
        assert!(text.contains("38510") && text.contains("kein Editor"), "{}", text);
    }

    #[test]
    fn meldet_freien_port_als_abgelehnt() {
        // Einen Port belegen und wieder freigeben: dort lauscht dann niemand. Hat ihn sich dazwischen ein anderes
        // Programm genommen, ist der nächste dran. Belegt halten geht nicht, macOS antwortet darauf gar nicht.
        let rt = tokio::runtime::Builder::new_current_thread().enable_all().build().unwrap();
        let mut texts = Vec::new();
        let refused = (0..5).any(|_| {
            let port = std::net::TcpListener::bind("127.0.0.1:0").unwrap().local_addr().unwrap().port();
            let connect = tokio_tungstenite::connect_async(format!("ws://127.0.0.1:{}", port));
            let text = match rt.block_on(async { tokio::time::timeout(std::time::Duration::from_secs(10), connect).await }) {
                Ok(Err(err)) => describe_connect_error(port, &err),
                Ok(Ok(_)) => format!("Auf Port {} kam eine Verbindung zustande", port),
                Err(_) => format!("Port {} antwortet nicht", port),
            };
            let refused = text.contains("lehnt ab");
            texts.push(text);
            refused
        });
        assert!(refused, "{:?}", texts);
    }
}
