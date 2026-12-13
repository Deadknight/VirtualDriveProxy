// Standard aa-proxy config types; values are strings at the WIT boundary.
use super::*;
const PRESETS: &str = include_str!("presets.json");
const IDS: &[&str] = &[
    "city_14",
    "four_cyl_sport",
    "three_cyl_turbo",
    "hot_hatch_turbo",
    "hot_hatch_na",
    "five_cyl_turbo",
    "inline_six",
    "v6_gt",
    "flat_six",
    "boxer_four_turbo",
    "v8_cross_plane",
    "v10_open",
    "v12",
    "diesel_four",
    "retro_coupe",
    "v8_supercharged",
    "carb_twin_cam",
    "twin_rotor_13",
    "vr6_golf",
    "w12_continental",
    "w16_hypercar",
    "v16_cadillac",
    "two_stroke_triple",
];
const LISTENERS: &[&str] = &[
    "Behind",
    "Cabin",
    "Under the hood",
    "In front",
    "Side",
    "Far away",
    "Ear in the tailpipe",
];
const COMPONENTS: &[&str] = &[
    "exhaust", "bay", "intake", "body", "wind", "tyres", "hiss", "jet", "turbo", "gearbox",
];
const GAINS: [i32; 10] = [100, 100, 50, 100, 0, 0, 15, 0, 100, 0];
const DEFAULT_COMPONENTS: &str = "exhaust,bay,intake,body,hiss,turbo";
const OPTIONS: &[(&str, &str, &[&str])] = &[
    (
        "engine-exhaust",
        "exhaust",
        &[
            "comfort",
            "no_muffler",
            "no_resonator",
            "sport",
            "stock",
            "straight",
        ],
    ),
    ("engine-routing", "routing", &["dual", "h", "single", "x"]),
    ("engine-pops", "pops", &["light", "none", "strong"]),
    (
        "engine-aspiration",
        "aspiration",
        &["natural", "supercharger", "turbo"],
    ),
    ("engine-turbo", "turbo", &["large", "medium", "small"]),
    (
        "engine-filter",
        "filter",
        &["cone", "panel", "stacks", "stock"],
    ),
    ("engine-carb", "carb", &["injection", "multi", "single"]),
    ("engine-fuel", "fuel", &["diesel", "petrol"]),
    (
        "engine-insulation",
        "insulation",
        &["light", "luxury", "standard", "stripped"],
    ),
    ("engine-gearbox", "gearbox", &["dog"]),
    ("engine-teeth", "teeth", &["spur"]),
    (
        "engine-boostControl",
        "boostControl",
        &["by_gear", "electronic", "spring"],
    ),
    ("engine-cycle", "cycle", &["four_stroke", "two_stroke"]),
];
fn entry(
    name: &str,
    typ: &str,
    description: &str,
    default: &str,
    options: Option<Vec<String>>,
) -> CustomConfigEntry {
    CustomConfigEntry {
        name: name.into(),
        typ: typ.into(),
        description: description.into(),
        default_value: default.into(),
        values: options,
    }
}
fn select(name: &str, description: &str, default: &str, values: &[&str]) -> CustomConfigEntry {
    entry(
        name,
        "select",
        description,
        default,
        Some(values.iter().map(|s| s.to_string()).collect()),
    )
}
fn integer(name: &str, description: &str, default: i32) -> CustomConfigEntry {
    entry(name, "integer", description, &default.to_string(), None)
}
fn boolean(name: &str, description: &str, default: bool) -> CustomConfigEntry {
    entry(
        name,
        "boolean",
        description,
        if default { "true" } else { "false" },
        None,
    )
}
pub fn entries() -> Vec<CustomConfigSection> {
    let mut audio = vec![
        select(
            "engine-preset",
            "RevForge engine preset",
            "v8_cross_plane",
            IDS,
        ),
        select("listener", "Listening position", "Behind", LISTENERS),
        integer(
            "gain-percent",
            "Motor mix gain (0–100); begin at 40–60 for lab testing",
            18,
        ),
        integer(
            "motor-volume-percent",
            "RevForge internal volume (0–100)",
            80,
        ),
        integer(
            "music-percent",
            "Original music volume while armed (0–100); 0 isolates motor",
            100,
        ),
        entry(
            "sound-components",
            "multi-select",
            "Enabled source layers; empty = all off",
            DEFAULT_COMPONENTS,
            Some(COMPONENTS.iter().map(|s| s.to_string()).collect()),
        ),
        boolean("keep-combustion", "Maintain combustion on coast", true),
        integer(
            "coast-load-percent",
            "Minimum engine load when combustion is kept (0–30)",
            12,
        ),
    ];
    audio.extend([integer("overboost-percent","Extra engine-only gain (100–200), soft limited",100),boolean("stereo-output","Stereo width on negotiated two-channel PCM; mono fallback",false),integer("stereo-width-percent","Stereo width (0–100)",65),boolean("notification-duck-enabled","Allow reduced engine overlay on explicit HU can-duck focus; protected channels still suspend",true),integer("notification-duck-percent","Engine level during HU can-duck focus (0–40)",20)]);
    for (i, k) in COMPONENTS.iter().enumerate() {
        audio.push(integer(
            &format!("mix-{k}-percent"),
            &format!("{k} source gain (0–100), when enabled"),
            GAINS[i],
        ));
    }
    let mut tune = vec![];
    for &(name, key, values) in OPTIONS {
        let mut v = vec!["preset-default"];
        v.extend_from_slice(values);
        tune.push(select(
            name,
            &format!("RevForge {key}; preset-default retains original"),
            "preset-default",
            &v,
        ));
    }
    tune.push(integer(
        "engine-redline-rpm",
        "Override redline RPM (1500–22000); 0 = preset",
        0,
    ));
    tune.push(integer(
        "engine-displacement-cc",
        "Override displacement (100–16000 cc); 0 = preset",
        0,
    ));
    tune.push(integer(
        "engine-bore-mm",
        "Override bore (35–150 mm); 0 = preset",
        0,
    ));
    tune.push(integer(
        "engine-boost-centibar",
        "Override boost (0–400 centibar); -1 = preset",
        -1,
    ));
    let mut motion = vec![
        boolean(
            "advanced-physics",
            "Android-derived road load and speed/grade physics",
            false,
        ),
        entry(
            "vehicle-profile-si",
            "string",
            "Actual vehicle SI JSON; blank = generic",
            DEFAULT_PROFILE,
            None,
        ),
        select(
            "rpm-source",
            "RPM source (real with virtual fallback)",
            "virtual",
            &["virtual", "real"],
        ),
        select(
            "gear-source",
            "Gear source (real with virtual fallback)",
            "virtual",
            &["virtual", "real", "hybrid"],
        ),
        boolean("manual-gear", "Default manual gear selection", false),
    ];
    motion.extend([
        select(
            "hu-imu-axis",
            "HU accelerometer: auto learns axis/offset from real speed; off by default",
            "off",
            &["off", "auto", "+x", "-x", "+y", "-y", "+z", "-z"],
        ),
        select(
            "hu-pitch-grade",
            "Experimental compass pitch sign for grade; off unless verified",
            "off",
            &["off", "positive-up", "negative-up"],
        ),
        boolean(
            "hu-parking-assist",
            "Suppress traction load at rest with confirmed parking brake (not gear P)",
            false,
        ),
        boolean(
            "cal-gearbox",
            "Opt-in CAL-derived load-aware shift model; legacy retained by default",
            false,
        ),
        select(
            "drive-mode",
            "Automatic shift character (CAL gearbox)",
            "sport",
            &["eco", "comfort", "sport", "track"],
        ),
        integer(
            "shift-duration-ms",
            "CAL gearbox shift duration (100–1200 ms)",
            280,
        ),
        boolean(
            "speed-interpolation",
            "Short causal speed ramp and bounded prediction",
            true,
        ),
        boolean(
            "gps-speed-fusion",
            "Use recent compatible HU GNSS speed as render-only assist",
            true,
        ),
        integer("virtual-idle-rpm", "Virtual idle RPM (500–2500)", 850),
        integer(
            "wheel-radius-mm",
            "Effective rolling radius (200–500 mm)",
            330,
        ),
        integer("final-drive-x100", "Final drive ratio x100 (100–800)", 355),
        integer(
            "upshift-redline-percent",
            "Upshift at 55–95% of engine redline",
            85,
        ),
        integer("downshift-rpm", "Downshift threshold RPM (600–2500)", 1450),
        entry(
            "virtual-gear-ratios",
            "string",
            "2–10 descending ratios (0.25–6.0), comma separated",
            "3.5,2.2,1.55,1.19,0.94,0.78",
            None,
        ),
    ]);
    let prod=vec![boolean("production-enabled","Continuous PCM mixing; requires real fresh speed and media focus; reconnect after changing mode",false),boolean("production-auto-start","Auto-start on valid media and real speed; reconnect after changing",true),integer("production-gain-percent","Production motor gain (0–65)",40),integer("production-music-percent","Production music volume (60–100)",100),boolean("production-normalize","Bounded motor RMS normalization and overlay limiter",true),boolean("production-local-control","Allow unauthenticated LAN WebSocket control; leave off for normal use",false)];
    let bench = vec![
        boolean(
            "bench-enabled",
            "Allow explicit lab arm. Never use while driving.",
            false,
        ),
        boolean(
            "bench-test-speed-enabled",
            "Synthetic speed ONLY on stationary lab/DHU; explicit arm still required",
            false,
        ),
        integer("bench-test-speed-kph", "Synthetic speed (0–160 km/h)", 36),
        integer(
            "bench-test-throttle-percent",
            "Synthetic load/throttle (0–100)",
            35,
        ),
        integer("bench-test-duration-sec", "Arm lease in seconds (1–60)", 60),
    ];
    vec![
        CustomConfigSection {
            title: "VirtualDrive — Production (RC)".into(),
            values: prod,
        },
        CustomConfigSection {
            title: "VirtualDrive — Audio".into(),
            values: audio,
        },
        CustomConfigSection {
            title: "VirtualDrive — Engine tuning".into(),
            values: tune,
        },
        CustomConfigSection {
            title: "VirtualDrive — Vehicle physics".into(),
            values: motion,
        },
        CustomConfigSection {
            title: "VirtualDrive — DHU bench".into(),
            values: bench,
        },
    ]
}
#[cfg(feature = "renderer")]
fn cfg(name: &str, default: &str) -> String {
    host::get_config(name).unwrap_or_else(|| default.into())
}
#[cfg(feature = "renderer")]
fn number(name: &str, default: i32) -> i32 {
    cfg(name, &default.to_string()).parse().unwrap_or(default)
}
#[cfg(feature = "renderer")]
fn enabled(name: &str, default: bool) -> bool {
    cfg(name, if default { "true" } else { "false" }) == "true"
}
#[cfg(feature = "renderer")]
fn apply_engine() {
    let wanted = cfg("engine-preset", "v8_cross_plane");
    let id = if IDS.contains(&wanted.as_str()) {
        wanted.as_str()
    } else {
        "v8_cross_plane"
    };
    let Ok(catalog) = serde_json::from_str::<Vec<Value>>(PRESETS) else {
        return;
    };
    let Some(mut p) = catalog.into_iter().find(|x| x["id"].as_str() == Some(id)) else {
        return;
    };
    let mut changed = false;
    for &(name, key, values) in OPTIONS {
        let v = cfg(name, "preset-default");
        if values.contains(&v.as_str()) {
            p[key] = json!(v);
            changed = true;
        }
    }
    for (name, key, min, max) in [
        ("engine-redline-rpm", "redlineRpm", 1500, 22000),
        ("engine-displacement-cc", "displacementCc", 100, 16000),
        ("engine-bore-mm", "boreMm", 35, 150),
    ] {
        let n = number(name, 0);
        if n >= min && n <= max {
            p[key] = json!(n);
            changed = true;
        }
    }
    let boost = number("engine-boost-centibar", -1);
    if (0..=400).contains(&boost) {
        p["boostBar"] = json!(boost as f64 / 100.);
        changed = true;
    }
    let redline = p["redlineRpm"].as_f64().unwrap_or(6000.);
    let boost = p["boostBar"].as_f64().unwrap_or(0.);
    let raw = if changed {
        p.to_string()
    } else {
        String::new()
    };
    let c_id = std::ffi::CString::new(id).expect("catalog ID");
    unsafe {
        render::vd_set_engine(
            c_id.as_ptr(),
            if raw.is_empty() {
                std::ptr::null()
            } else {
                raw.as_ptr()
            },
            raw.len(),
            redline,
            boost,
        );
    }
}
#[cfg(feature = "renderer")]
pub fn apply(name: &str) {
    let all = name.is_empty();
    let wants = |k: &str| all || name == k;
    unsafe {
        if wants("production-enabled") || wants("production-auto-start") {
            render::vd_set_production(
                enabled("production-enabled", false) as i32,
                enabled("production-auto-start", true) as i32,
            );
        }
        if wants("hu-imu-axis") {
            render::vd_set_setting(
                43,
                match cfg("hu-imu-axis", "off").as_str() {
                    "+x" => 1,
                    "-x" => -1,
                    "+y" => 2,
                    "-y" => -2,
                    "+z" => 3,
                    "-z" => -3,
                    "auto" => 4,
                    _ => 0,
                },
            );
        }
        if wants("hu-pitch-grade") {
            render::vd_set_setting(
                44,
                match cfg("hu-pitch-grade", "off").as_str() {
                    "positive-up" => 1,
                    "negative-up" => -1,
                    _ => 0,
                },
            );
        }
        if wants("hu-parking-assist") {
            render::vd_set_setting(45, enabled("hu-parking-assist", false) as i32);
        }
        if wants("cal-gearbox") {
            render::vd_set_setting(40, enabled("cal-gearbox", false) as i32);
        }
        if wants("drive-mode") {
            render::vd_set_setting(
                41,
                match cfg("drive-mode", "sport").as_str() {
                    "eco" => 0,
                    "comfort" => 1,
                    "track" => 4,
                    _ => 2,
                },
            );
        }
        if wants("shift-duration-ms") {
            render::vd_set_setting(42, number("shift-duration-ms", 280));
        }
        if wants("production-gain-percent") {
            render::vd_set_setting(30, number("production-gain-percent", 40));
        }
        if wants("production-music-percent") {
            render::vd_set_setting(31, number("production-music-percent", 100));
        }
        if wants("speed-interpolation") {
            render::vd_set_setting(33, enabled("speed-interpolation", true) as i32);
        }
        if wants("gps-speed-fusion") {
            render::vd_set_setting(34, enabled("gps-speed-fusion", true) as i32);
        }
        if wants("production-normalize") {
            render::vd_set_setting(32, enabled("production-normalize", true) as i32);
        }
        if wants("overboost-percent") {
            render::vd_set_setting(35, number("overboost-percent", 100));
        }
        if wants("stereo-output") {
            render::vd_set_setting(36, enabled("stereo-output", false) as i32);
        }
        if wants("stereo-width-percent") {
            render::vd_set_setting(37, number("stereo-width-percent", 65));
        }
        if wants("notification-duck-enabled") {
            render::vd_set_setting(38, enabled("notification-duck-enabled", true) as i32);
        }
        if wants("notification-duck-percent") {
            render::vd_set_setting(39, number("notification-duck-percent", 20));
        }
        if wants("gain-percent") {
            render::vd_set_gain(number("gain-percent", 18));
        }
        if wants("listener") {
            let v = cfg("listener", "Behind");
            render::vd_set_setting(
                0,
                LISTENERS.iter().position(|x| *x == v.as_str()).unwrap_or(0) as i32,
            );
        }
        for (i, k, d) in [
            (1, "motor-volume-percent", 80),
            (2, "music-percent", 100),
            (3, "coast-load-percent", 12),
            (6, "bench-test-speed-kph", 36),
            (7, "bench-test-throttle-percent", 35),
            (8, "bench-test-duration-sec", 60),
            (13, "virtual-idle-rpm", 850),
            (14, "wheel-radius-mm", 330),
            (15, "final-drive-x100", 355),
            (16, "upshift-redline-percent", 85),
            (17, "downshift-rpm", 1450),
        ] {
            if wants(k) {
                render::vd_set_setting(i, number(k, d));
            }
        }
        for (i, k, d) in [
            (4, "keep-combustion", true),
            (5, "bench-test-speed-enabled", false),
            (10, "manual-gear", false),
        ] {
            if wants(k) {
                render::vd_set_setting(i, enabled(k, d) as i32);
            }
        }
        if wants("rpm-source") {
            render::vd_set_setting(11, (cfg("rpm-source", "virtual") == "real") as i32);
        }
        if wants("gear-source") {
            render::vd_set_setting(
                12,
                match cfg("gear-source", "virtual").as_str() {
                    "real" => 1,
                    "hybrid" => 2,
                    _ => 0,
                },
            );
        }
        if wants("virtual-gear-ratios") {
            let raw = cfg("virtual-gear-ratios", "3.5,2.2,1.55,1.19,0.94,0.78");
            let parsed = raw
                .split(',')
                .map(|v| v.trim().parse::<f64>())
                .collect::<Result<Vec<_>, _>>();
            if let Ok(v) = parsed {
                if (2..=10).contains(&v.len())
                    && v.iter().all(|n| n.is_finite() && (0.25..=6.).contains(n))
                    && v.windows(2).all(|w| w[0] > w[1])
                {
                    render::vd_set_ratios_n(v.as_ptr(), v.len());
                } else {
                    host::error("VirtualDrive: invalid gear ratios; keeping prior ratios");
                }
            }
        }
        if wants("sound-components") {
            let raw = cfg("sound-components", DEFAULT_COMPONENTS);
            let values: Vec<String> = if raw.trim_start().starts_with('[') {
                serde_json::from_str(&raw).unwrap_or_default()
            } else {
                raw.split(',').map(|v| v.trim().to_string()).collect()
            };
            let mut mask = 0;
            for (i, k) in COMPONENTS.iter().enumerate() {
                if values.iter().any(|v| v.as_str() == *k) {
                    mask |= 1 << i;
                }
            }
            render::vd_set_setting(9, mask);
        }
        for (i, k) in COMPONENTS.iter().enumerate() {
            let key = format!("mix-{k}-percent");
            if wants(&key) {
                render::vd_set_setting(20 + i as i32, number(&key, GAINS[i]));
            }
        }
    }
    if all || name.starts_with("engine-") {
        apply_engine();
    }
}
