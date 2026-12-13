// aa-proxy app-services extension, additive to the original host interface.
wit_bindgen::generate!({path:"wit",world:"packet-hook"});
// The world macro already exports ConfigView, CustomConfigSection, Decision, ModifyContext and Packet.
use aa::packet::{
    app_services, host,
    types::{CustomConfigEntry, ProxyType},
    vehicle_data, ws_events,
};
struct Hook;
mod settings;
use serde_json::{json, Value};
use std::cell::RefCell;
#[derive(Default)]
struct Keys {
    session: u64,
    up: Option<u64>,
    down: Option<u64>,
    enabled: bool,
    learn: i32,
    last: u64,
    pressed: Option<u64>,
    rpm: i32,
    gear: i32,
}
thread_local! { static KEYS:RefCell<Keys>=RefCell::new(Keys::default()); }
thread_local! { static WS_COUNTS: RefCell<std::collections::BTreeMap<String,u64>>=RefCell::new(Default::default()); }
fn state() -> Value {
    serde_json::from_str(&vehicle_data::get_state()).unwrap_or(Value::Null)
}
fn sync_session(k: &mut Keys, v: &Value) {
    let epoch = v["session"].as_u64().unwrap_or(0);
    if k.session != epoch || v["active"].as_bool() != Some(true) {
        *k = Keys {
            session: epoch,
            ..Default::default()
        };
    }
}
fn allowed(v: &Value, code: u64) -> bool {
    (87..=90).contains(&code)
        && v["input_channels"].as_object().is_some_and(|m| {
            m.values().any(|a| {
                a.as_array()
                    .is_some_and(|x| x.iter().any(|n| n.as_u64() == Some(code)))
            })
        })
}
fn status_extra(base: String, discover: bool) -> String {
    let mut b: Value =
        serde_json::from_str(&base).unwrap_or_else(|_| json!({"error":"invalid renderer status"}));
    let v = state();
    #[cfg(feature = "renderer")]
    PROFILE_STATE.with(|p| {
        let p = p.borrow();
        b["runtime"] =
            serde_json::from_str::<Value>(&render::runtime_status()).unwrap_or(Value::Null);
        if b["runtime"]["production"].as_bool() == Some(true) {
            b["mode"] = json!("revforge-production");
        }
        b["sensor_diag"] =
            serde_json::from_str::<Value>(&render::sensor_status()).unwrap_or(Value::Null);
        b["motion_diag"] =
            serde_json::from_str::<Value>(&render::motion_status()).unwrap_or(Value::Null);
        b["audio_diag"] =
            serde_json::from_str::<Value>(&render::audio_status()).unwrap_or(Value::Null);
        b["profile_valid"] = json!(p.0);
        b["vehicle_profile"] = json!(&p.1);
    });
    b["ws_events"] = WS_COUNTS.with(|c| json!(&*c.borrow()));
    // No raw SDR bytes over the 12KB command reply; WIT callers can access all bytes.
    if discover {
        b["raw_sdr_bytes"] = json!(vehicle_data::get_sdr().map(|x| x.len()).unwrap_or(0));
    }
    // App-services replies are capped at 12KB. Keep raw SDR in WIT, not in the reply.
    if v.to_string().len() + b.to_string().len() <= 11000 {
        b["vehicle"] = v.clone();
    } else {
        b["vehicle"] = json!({"active":v["active"],"session":v["session"],"sdr_bytes":v["sdr_bytes"],"sensor_channels":v["sensor_channels"],"requested":v["requested"],"summary_truncated":true});
    }
    KEYS.with(|k| {
        let mut k = k.borrow_mut();
        sync_session(&mut k, &v);
        b["steering"] = json!({"up":k.up,"down":k.down,"enabled":k.enabled,"learning":k.learn});
    });
    b.to_string()
}
#[cfg(feature = "renderer")]
fn input_key(pkt: &Packet) -> bool {
    if !matches!(pkt.proxy_type, ProxyType::HeadUnit)
        || pkt.message_id != 0x8001
        || (pkt.packet_flags & 3) != 3
    {
        return false;
    }
    let v = state();
    if v["current_key_packet"].as_bool() != Some(true) {
        return false;
    }
    let event = &v["last_key"];
    if event["channel"].as_u64() != Some(pkt.channel as u64)
        || event["pure"].as_bool() != Some(true)
    {
        return false;
    }
    // Avoid treating an unrelated report as the previously observed key: host state is
    // only used for the exact pure key report (seq changes on each report).
    let Some(seq) = event["seq"].as_u64() else {
        return false;
    };
    let e = &event["keys"][0];
    let Some(code) = e["code"].as_u64() else {
        return false;
    };
    let Some(down) = e["down"].as_bool() else {
        return false;
    };
    KEYS.with(|cell| {
        let mut k = cell.borrow_mut();
        sync_session(&mut k, &v);
        if seq == k.last {
            return false;
        }
        k.last = seq;
        if !down {
            if k.pressed == Some(code) {
                k.pressed = None;
                return true;
            }
            return false;
        }
        if !allowed(&v, code) {
            return false;
        }
        if k.learn != 0 && !e["longpress"].as_bool().unwrap_or(false) {
            if k.learn == 1 && k.down != Some(code) {
                k.up = Some(code);
            } else if k.learn == -1 && k.up != Some(code) {
                k.down = Some(code);
            }
            k.learn = 0;
            return false;
        }
        if k.pressed == Some(code) {
            return true;
        }
        if !k.enabled || k.pressed.is_some() || unsafe { render::vd_manual_active() } == 0 {
            return false;
        }
        let delta = if k.up == Some(code) {
            1
        } else if k.down == Some(code) {
            -1
        } else {
            return false;
        };
        unsafe {
            render::vd_shift(delta);
        };
        k.pressed = Some(code);
        true
    })
}
const TOPIC: &str = "virtualdrive.control";
#[cfg(feature = "renderer")]
mod render {
    use std::ffi::{c_char, CStr};
    extern "C" {
        pub fn vd_reset();
        pub fn vd_set_production(enabled: i32, automatic: i32);
        pub fn vd_set_profile_valid(ok: i32);
        pub fn vd_resume() -> i32;
        fn vd_runtime_status() -> *const c_char;
        pub fn vd_set_advanced(on: i32);
        pub fn vd_set_profile(
            m: f64,
            p: f64,
            z: f64,
            cd: f64,
            rr: f64,
            e: f64,
            abc: i32,
            a: f64,
            b: f64,
            c: f64,
        ) -> i32;
        pub fn vd_set_bench(enabled: i32);
        pub fn vd_set_gain(percent: i32);
        pub fn vd_set_setting(id: i32, value: i32);
        pub fn vd_set_ratios_n(ratios: *const f64, n: usize);
        fn vd_motion_status() -> *const c_char;
        fn vd_sensor_status() -> *const c_char;
        pub fn vd_set_engine(
            id: *const c_char,
            raw: *const u8,
            len: usize,
            redline: f64,
            boost: f64,
        );
        pub fn vd_set_manual(enabled: i32);
        pub fn vd_set_sources(rpm: i32, gear: i32);
        pub fn vd_manual_active() -> i32;
        pub fn vd_shift(delta: i32) -> i32;
        pub fn vd_arm() -> i32;
        pub fn vd_arm_tone() -> i32;
        fn vd_audio_status() -> *const c_char;
        pub fn vd_hold() -> i32;
        pub fn vd_stop();
        pub fn vd_packet(
            hu: i32,
            channel: u32,
            flags: u32,
            id: u32,
            data: *mut u8,
            size: usize,
        ) -> i32;
        fn vd_status() -> *const c_char;
    }
    pub fn sensor_status() -> String {
        unsafe {
            CStr::from_ptr(vd_sensor_status())
                .to_string_lossy()
                .into_owned()
        }
    }
    pub fn motion_status() -> String {
        unsafe {
            CStr::from_ptr(vd_motion_status())
                .to_string_lossy()
                .into_owned()
        }
    }
    pub fn runtime_status() -> String {
        unsafe {
            CStr::from_ptr(vd_runtime_status())
                .to_string_lossy()
                .into_owned()
        }
    }
    pub fn audio_status() -> String {
        unsafe {
            CStr::from_ptr(vd_audio_status())
                .to_string_lossy()
                .into_owned()
        }
    }
    pub fn status() -> String {
        unsafe { CStr::from_ptr(vd_status()).to_string_lossy().into_owned() }
    }
}
#[cfg(not(feature = "renderer"))]
mod probe {
    use std::cell::RefCell;
    #[derive(Default)]
    pub struct Counters {
        pub hu: u64,
        pub md: u64,
        pub discovery: u64,
        pub sensor_batch: u64,
        pub data_candidates: u64,
        pub last_sensor: Option<u8>,
        pub last_audio: Vec<u8>,
    }
    thread_local! {pub static C:RefCell<Counters>=RefCell::new(Counters::default());}
    pub fn status() -> String {
        C.with(|c|{let c=c.borrow();let sensor=c.last_sensor.map(|v|v.to_string()).unwrap_or("null".into());format!("{{\"mode\":\"observe-only\",\"armed\":false,\"hu_packets\":{},\"md_packets\":{},\"discovery\":{},\"sensor_batch_candidates\":{},\"data_candidates\":{},\"context_sensor\":{},\"context_audio\":{:?},\"mixed\":0}}",c.hu,c.md,c.discovery,c.sensor_batch,c.data_candidates,sensor,c.last_audio)})
    }
}
const DEFAULT_PROFILE: &str = r#"{"schema":"virtualdrive.vehicle.si.v1","name":"Generic EV (estimated)","mass_kg":1900,"power_kw":220,"zero_to_100_s":6.5,"cd_a_m2":0.60,"crr":0.011,"efficiency":0.90}"#;
#[cfg(feature = "renderer")]
thread_local! { static PROFILE_STATE:RefCell<(bool,String)>=RefCell::new((false,String::new())); }
#[cfg(feature = "renderer")]
fn apply_profile(raw: &str) -> Option<String> {
    if raw.len() > 16384 {
        return None;
    }
    let v: Value = serde_json::from_str(if raw.trim().is_empty() {
        DEFAULT_PROFILE
    } else {
        raw
    })
    .ok()?;
    if v["schema"].as_str() != Some("virtualdrive.vehicle.si.v1") {
        return None;
    }
    let name = v["name"].as_str()?;
    if name.trim().is_empty() || name.chars().count() > 180 {
        return None;
    }
    let (abc, a, b, c) = if let Some(r) = v.get("road_load") {
        if r["speed_unit"].as_str() != Some("m/s") || r["force_unit"].as_str() != Some("N") {
            return None;
        }
        (1, r["a"].as_f64()?, r["b"].as_f64()?, r["c"].as_f64()?)
    } else {
        (0, 0., 0., 0.)
    };
    let e = if let Some(x) = v.get("efficiency") {
        x.as_f64()?
    } else {
        0.90
    };
    let ok = unsafe {
        render::vd_set_profile(
            v["mass_kg"].as_f64()?,
            v["power_kw"].as_f64()?,
            v["zero_to_100_s"].as_f64()?,
            v["cd_a_m2"].as_f64()?,
            v["crr"].as_f64()?,
            e,
            abc,
            a,
            b,
            c,
        )
    };
    if ok == 1 {
        Some(name.to_owned())
    } else {
        None
    }
}
#[cfg(feature = "renderer")]
fn set_profile(raw: &str, advanced: bool) {
    let name = apply_profile(raw);
    let valid = name.is_some();
    PROFILE_STATE
        .with(|p| *p.borrow_mut() = (valid, name.unwrap_or_else(|| "Invalid SI profile".into())));
    unsafe {
        render::vd_set_advanced((advanced && valid) as i32);
        render::vd_set_profile_valid(valid as i32);
    }
    if !valid {
        host::error("VirtualDrive: invalid SI profile; advanced physics disabled until corrected");
    }
}
impl Guest for Hook {
    fn on_create() {
        KEYS.with(|k| *k.borrow_mut() = Keys::default());
        WS_COUNTS.with(|c| c.borrow_mut().clear());
        #[cfg(not(feature = "renderer"))]
        for topic in ["speed", "vehicle.raw", "vehicle.input"] {
            if !ws_events::subscribe(topic) {
                host::info(&format!("VirtualDrive subscription rejected: {topic}"));
            }
        }
        if !app_services::register_service(24120, TOPIC) {
            host::info("VirtualDrive app-services registration rejected");
        }
        #[cfg(feature = "renderer")]
        unsafe {
            render::vd_reset();
            render::vd_set_bench(
                (host::get_config("bench-enabled").as_deref() == Some("true")) as i32,
            );
        }
        #[cfg(not(feature = "renderer"))]
        probe::C.with(|c| *c.borrow_mut() = Default::default());
        #[cfg(feature = "renderer")]
        set_profile(
            &host::get_config("vehicle-profile-si").unwrap_or_else(|| DEFAULT_PROFILE.into()),
            host::get_config("advanced-physics").as_deref() == Some("true"),
        );
        #[cfg(feature = "renderer")]
        settings::apply("");
        host::info("VirtualDrive independent hook loaded; production disabled by default; bench is explicit");
    }
    fn on_destroy() {
        #[cfg(feature = "renderer")]
        unsafe {
            render::vd_stop();
        }
    }
    fn custom_configs() -> Vec<CustomConfigSection> {
        settings::entries()
    }
    fn on_config_changed(name: String, value: String) {
        #[cfg(feature = "renderer")]
        unsafe {
            match name.as_str() {
                "bench-enabled" => render::vd_set_bench((value == "true") as i32),
                "vehicle-profile-si" => set_profile(
                    &value,
                    host::get_config("advanced-physics").as_deref() == Some("true"),
                ),
                "advanced-physics" => {
                    let valid = PROFILE_STATE.with(|p| p.borrow().0);
                    render::vd_set_advanced((value == "true" && valid) as i32);
                }
                _ => settings::apply(&name),
            }
        }
        #[cfg(not(feature = "renderer"))]
        let _ = (name, value);
    }
    #[allow(unused_mut, unused_variables)]
    fn modify_packet(ctx: ModifyContext, mut pkt: Packet, _cfg: ConfigView) -> Decision {
        #[cfg(feature = "renderer")]
        {
            if pkt.message_id == 0x8001
                && host::get_config("production-enabled").as_deref() != Some("true")
                && input_key(&pkt)
            {
                return Decision::Drop;
            }
            let hu = matches!(pkt.proxy_type, ProxyType::HeadUnit) as i32;
            // Never take a sensor batch from the outgoing HU leg.
            if hu == 1
                && (pkt.message_id == 0x8003
                    || (pkt.message_id == 0x8004 && ctx.sensor_channel == Some(pkt.channel)))
                && state()["raw_hu_packet"].as_bool() != Some(true)
            {
                return Decision::Forward;
            }
            let changed = unsafe {
                render::vd_packet(
                    hu,
                    pkt.channel as u32,
                    pkt.packet_flags as u32,
                    pkt.message_id as u32,
                    pkt.payload.as_mut_ptr(),
                    pkt.payload.len(),
                )
            };
            if changed == 1 {
                host::replace_current(&pkt);
            }
        }
        #[cfg(not(feature = "renderer"))]
        probe::C.with(|c| {
            let mut c = c.borrow_mut();
            if matches!(pkt.proxy_type, ProxyType::HeadUnit) {
                c.hu += 1;
                if pkt.channel == 0 && pkt.message_id == 6 {
                    c.discovery += 1;
                }
                if pkt.message_id == 32771 && ctx.sensor_channel == Some(pkt.channel) {
                    c.sensor_batch += 1;
                }
                if pkt.message_id == 0 && ctx.audio_channels.contains(&pkt.channel) {
                    c.data_candidates += 1;
                }
                c.last_sensor = ctx.sensor_channel;
                if c.last_audio != ctx.audio_channels {
                    c.last_audio = ctx.audio_channels;
                }
            } else {
                c.md += 1;
            }
        });
        Decision::Forward
    }
    fn ws_script_handler(topic: String, payload: String) -> String {
        if matches!(topic.as_str(), "speed" | "vehicle.raw" | "vehicle.input") {
            // Telemetry notification only; never change renderer or shift from this bus.
            WS_COUNTS.with(|c| {
                let mut c = c.borrow_mut();
                let count = c.entry(topic).or_default();
                *count = count.saturating_add(1);
            });
            return String::new();
        }
        // Unique request topic for optional Companion IPC bridge; old clients still work.
        let bridge = topic
            .strip_prefix("virtualdrive.control.")
            .map(|id| id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit()))
            .unwrap_or(false);
        if topic != TOPIC && !bridge {
            return String::new();
        }
        #[cfg(feature = "renderer")]
        {
            match payload.as_str() {
                "status" | "discover" => {}
                p if p.starts_with("audio:") => {
                    if host::get_config("production-local-control").as_deref() != Some("true") {
                        return "{\"error\":\"Live override disabled; use Companion config API or explicit trusted-lab local control\"}".into();
                    }
                    let Some((key, val)) = p[6..].split_once(':') else {
                        return "{\"error\":\"invalid audio command\"}".into();
                    };
                    let (id, lo, hi) = match key {
                        "gain" => (30, 0, 65),
                        "music" => (31, 60, 100),
                        "overboost" => (35, 100, 200),
                        "stereo" => (36, 0, 1),
                        "width" => (37, 0, 100),
                        "duck" => (38, 0, 1),
                        "duck-percent" => (39, 0, 40),
                        "cal-gearbox" => (40, 0, 1),
                        "drive-mode" => (41, 0, 4),
                        "shift-ms" => (42, 100, 1200),
                        _ => return "{\"error\":\"unknown setting\"}".into(),
                    };
                    let Ok(n) = val.parse::<i32>() else {
                        return "{\"error\":\"invalid setting value\"}".into();
                    };
                    if n < lo || n > hi || (id == 41 && n == 3) {
                        return "{\"error\":\"setting out of range\"}".into();
                    }
                    unsafe {
                        render::vd_set_setting(id, n);
                    }
                }
                "manual:on" | "manual:off" => unsafe {
                    render::vd_set_manual((payload == "manual:on") as i32)
                },
                "shift:up" | "shift:down" => {
                    if unsafe { render::vd_shift(if payload == "shift:up" { 1 } else { -1 }) } == 0
                    {
                        return "{\"error\":\"shift refused: require armed manual mode, valid speed, safe RPM and gear\"}".into();
                    }
                }
                "learn:up" | "learn:down" => KEYS.with(|c| {
                    let mut k = c.borrow_mut();
                    sync_session(&mut k, &state());
                    k.enabled = false;
                    k.last = state()["last_key"]["seq"].as_u64().unwrap_or(0);
                    k.learn = if payload == "learn:up" { 1 } else { -1 };
                }),
                "steering:on" | "steering:off" => {
                    let ok = KEYS.with(|c| {
                        let mut k = c.borrow_mut();
                        let v = state();
                        sync_session(&mut k, &v);
                        if payload == "steering:off" {
                            k.enabled = false;
                            return true;
                        }
                        if let (Some(a), Some(b)) = (k.up, k.down) {
                            if a != b && allowed(&v, a) && allowed(&v, b) {
                                k.enabled = true;
                                return true;
                            }
                        }
                        false
                    });
                    if !ok {
                        return "{\"error\":\"learn two advertised media keys first\"}".into();
                    }
                }
                p if p.starts_with("rpm-source:") || p.starts_with("gear-source:") => {
                    let ok = KEYS.with(|c| {
                        let mut k = c.borrow_mut();
                        sync_session(&mut k, &state());
                        let Some((name, val)) = p.split_once(':') else {
                            return false;
                        };
                        match (name, val) {
                            ("rpm-source", "virtual") => k.rpm = 0,
                            ("rpm-source", "real") => k.rpm = 1,
                            ("gear-source", "virtual") => k.gear = 0,
                            ("gear-source", "real") => k.gear = 1,
                            ("gear-source", "hybrid") => k.gear = 2,
                            _ => return false,
                        }
                        unsafe { render::vd_set_sources(k.rpm, k.gear) };
                        true
                    });
                    if !ok {
                        return "{\"error\":\"invalid source\"}".into();
                    }
                }
                "arm-tone" => unsafe {
                    render::vd_arm_tone();
                },
                "arm-bench" => unsafe {
                    render::vd_arm();
                },
                "hold-bench" => {
                    if unsafe { render::vd_hold() } == 0 {
                        return "{\"error\":\"hold needs a recent sensor speed and bench-enabled\"}".into();
                    }
                }
                "resume" => {
                    if unsafe { render::vd_resume() } == 0 {
                        return "{\"error\":\"production mode required\"}".into();
                    }
                }
                "stop" => unsafe { render::vd_stop() },
                p if p.starts_with("gain:") => {
                    if let Ok(v) = p[5..].parse::<i32>() {
                        unsafe {
                            render::vd_set_gain(v);
                        }
                    }
                }
                _ => return "{\"error\":\"unknown command\"}".into(),
            };
            status_extra(render::status(), payload == "discover")
        }
        #[cfg(not(feature = "renderer"))]
        {
            if payload == "status" || payload == "stop" || payload == "discover" {
                status_extra(probe::status(), payload == "discover")
            } else {
                "{\"error\":\"observe-only build; renderer unavailable\"}".into()
            }
        }
    }
}
export!(Hook);
