//! Native Companion car UI, schema v1. Data only; each action is validated here.
use super::{host, json, render, settings, Value};

fn parsed(s: String) -> Value { serde_json::from_str(&s).unwrap_or(Value::Null) }
fn error(s: &str) -> String { json!({"error":s}).to_string() }
fn num(v: &Value, k: &str, default: i64) -> i64 { v[k].as_i64().unwrap_or(default) }
fn flag(v: &Value, k: &str) -> bool { v[k].as_bool().unwrap_or(false) }
fn label(id: &str, title: &str, text: String) -> Value { json!({"id":id,"type":"label","title":title,"text":text}) }
fn button(id: &str, title: &str, text: &str, icon: &str, enabled: bool) -> Value { json!({"id":id,"type":"button","title":title,"text":text,"icon":icon,"action":id,"enabled":enabled}) }
fn nav(id: &str, title: &str, text: &str, page: &str) -> Value { json!({"id":id,"type":"navigate","title":title,"text":text,"page":page,"icon":"settings"}) }
fn step(id: &str,title: &str,value: i64,min: i64,max: i64,delta: i64,enabled: bool) -> Value { json!({"id":id,"type":"stepper","title":title,"text":format!("{}%",value),"action":id,"value":value.clamp(min,max),"min":min,"max":max,"step":delta,"enabled":enabled}) }
fn toggle(id: &str,title: &str,value: bool,enabled: bool) -> Value { json!({"id":id,"type":"toggle","title":title,"text":if value {"On"} else {"Off"},"action":id,"value":value,"enabled":enabled}) }
fn choices(id: &str,title: &str, selected: &str, options: Vec<Value>, enabled: bool, parked: bool) -> Value {
    let text=options.iter().find(|x|x["id"].as_str()==Some(selected)).and_then(|x|x["title"].as_str()).unwrap_or(selected);
    json!({"id":id,"type":"select","title":title,"text":text,"action":id,"value":selected,"options":options,"enabled":enabled,"parked":parked})
}
fn opts(items: &[(&str,&str)]) -> Vec<Value> { items.iter().map(|(id,title)|json!({"id":id,"title":title})).collect() }
fn control_allowed() -> bool { host::get_config("companion-ui-enabled").as_deref()==Some("true") }
fn safe_engine_change(s: &Value,r: &Value) -> bool { flag(s,"speed_fresh") && s["speed_kph"].as_f64().is_some_and(|v|v>=0.0 && v<0.5) && flag(r,"production") && flag(r,"paused") }
fn gain(r: &Value) -> i64 { num(r,"production_gain",40) }
fn vol(r: &Value) -> i64 { ((gain(r)*num(r,"overboost_percent",100)+32)/65).clamp(0,200) }
fn choose_index(v: &Value,k: &str,ids: &[&str],fallback: usize)->String { ids.get(num(v,k,fallback as i64).max(0) as usize).unwrap_or(&ids[fallback]).to_string() }
fn page(id: &str) -> String {
    let s=parsed(render::status()); let r=parsed(render::runtime_status()); let a=parsed(render::audio_status()); let m=parsed(render::motion_status());
    let enabled=control_allowed() && flag(&r,"production"); let can_change=enabled && safe_engine_change(&s,&r);
    let preset=a["preset"].as_str().unwrap_or("v8_cross_plane");
    let (title,items)=match id {
        "main" => ("VirtualDrive",vec![
            step("volume","Engine volume",vol(&r),0,200,5,enabled),
            label("speed","CAR speed / gear",format!("{:.0} km/h | Gear {} | {} RPM",s["speed_kph"].as_f64().unwrap_or(0.0),num(&s,"gear",0),num(&s,"rpm",0))),
            button("start","Start engine + music",r["state"].as_str().unwrap_or("Unavailable"),"play",enabled),
            button("stop","Stop engine",if flag(&r,"paused"){"Stopped"}else{"Stop sound"},"stop",enabled),
            nav("settings","Settings",preset,"settings")]),
        "settings" => ("VirtualDrive settings",vec![nav("audio","Audio settings","Volume / output / spatial","audio"),
            choices("drive-mode","Drive mode",&choose_index(&m,"drive_mode",&["eco","comfort","sport","sport","track"],2),opts(&[("eco","Eco"),("comfort","Comfort"),("sport","Sport"),("track","Track")]),enabled,false),
            nav("engine","Engine / gearbox / position",preset,"engine"),nav("spatial","Spatial / mix settings","Engine / exhaust / listener","spatial"),nav("transmission","Transmission","Virtual gearbox / manual shift","transmission")]),
        "audio" => ("Audio settings",vec![step("volume","Engine volume",vol(&r),0,200,5,enabled),
            step("music","Original music level",num(&r,"production_music",100),60,100,5,enabled),
            choices("output","Audio output",if flag(&r,"spatial_enabled")&&flag(&r,"stereo_enabled"){"spatial"}else if flag(&r,"stereo_enabled"){"stereo"}else{"mono"},opts(&[("mono","Mono"),("stereo","Stereo"),("spatial","Spatial")]),enabled,false),
            step("width","Stereo width",num(&r,"stereo_width_percent",65),0,100,5,enabled),toggle("duck","Notification ducking",flag(&r,"duck_enabled"),enabled),step("duck-percent","Ducking level",num(&r,"duck_percent",20),0,40,5,enabled)]),
        "engine" => {
            let mut factory=vec![];
            for (id,name) in settings::ui_presets() { factory.push(json!({"id":id,"title":name})); }
            ("Engine settings",vec![label("backend","Sound engine","RevForge".into()),
                choices("preset","Engine preset",preset,factory,can_change,true),
                nav("transmission","Transmission","Virtual / real / hybrid","transmission"),
                nav("spatial","Listening position","Spatial placement","spatial"),
                label("preset-note","Preset changes","Stop engine and vehicle first. Advanced tuning and saved engines: Proxy app.".into())])
        },
        "transmission" => ("Transmission settings",vec![toggle("cal-gearbox","Load-aware gearbox",flag(&m,"cal_gearbox"),enabled),
            toggle("manual","Manual shift mode",flag(&s,"manual"),enabled),
            json!({"id":"gear-shift","type":"actions","title":"Gear shift","text":format!("Gear {} | {} RPM",num(&s,"gear",0),num(&s,"rpm",0)),"enabled":enabled&&flag(&s,"manual"),"actions":[{"id":"shift-down","title":"Downshift","icon":"minus"},{"id":"shift-up","title":"Upshift","icon":"plus"}]}),
            choices("gear-source","Gear source",&choose_index(&s,"gear_source",&["virtual","real","hybrid"],0),opts(&[("virtual","Virtual"),("real","Real"),("hybrid","Hybrid")]),enabled,false),
            choices("rpm-source","RPM source",&choose_index(&s,"rpm_source",&["virtual","real"],0),opts(&[("virtual","Virtual"),("real","Real")]),enabled,false)]),
        "spatial" => ("Spatial / mix settings",vec![toggle("spatial","Spatial stereo",flag(&r,"spatial_enabled")&&flag(&r,"stereo_enabled"),enabled),
            step("background","Background mix",num(&r,"background_mix_percent",100),0,100,5,enabled),
            step("reflections","Cabin reflections",num(&r,"cabin_reflections_percent",35),0,100,5,enabled),step("bass-focus","Bass focus",num(&r,"bass_focus_percent",80),0,100,5,enabled),
            choices("engine-position","Engine position",&choose_index(&r,"engine_position",&["front","mid","rear"],0),opts(&[("front","Front"),("mid","Mid"),("rear","Rear")]),enabled,false),
            choices("exhaust-position","Exhaust position",&choose_index(&r,"exhaust_position",&["left","right","dual","center"],2),opts(&[("left","Left"),("right","Right"),("dual","Dual"),("center","Center")]),enabled,false),
            choices("spatial-listener","Listening position",&choose_index(&r,"spatial_listener",&["driver","passenger","center"],2),opts(&[("driver","Driver"),("passenger","Passenger"),("center","Center")]),enabled,false)]),
        _ => return error("Unknown page"),
    };
    json!({"ui_version":1,"id":id,"template":"list","title":title,"items":items}).to_string()
}
fn set_num(value:&Value,id:i32,min:i64,max:i64)->Result<(), &'static str>{let n=value.as_i64().filter(|n|(min..=max).contains(n)).ok_or("Invalid value")?;unsafe{render::vd_set_setting(id,n as i32)};Ok(())}
fn set_bool(value:&Value,id:i32)->Result<(), &'static str>{let n=value.as_bool().ok_or("Invalid toggle")?;unsafe{render::vd_set_setting(id,n as i32)};Ok(())}
fn choice(value:&Value,id:i32,ids:&[&str])->Result<(), &'static str>{let n=value.as_str().and_then(|v|ids.iter().position(|x|*x==v)).ok_or("Invalid option")?;unsafe{render::vd_set_setting(id,n as i32)};Ok(())}
fn action(raw:&str)->Result<(), &'static str>{
    if !control_allowed(){return Err("Enable Companion car UI in AAP")}
    let r=parsed(render::runtime_status()); if !flag(&r,"production"){return Err("Enable production mode in AAP")}
    let a:Value=serde_json::from_str(raw).map_err(|_|"Invalid action")?;let id=a["id"].as_str().ok_or("Missing action ID")?; let v=&a["value"];
    match id {
        "start"=>{if unsafe{render::vd_resume()}==0{return Err("Resume refused")}},
        "stop"=>unsafe{render::vd_stop()},
        "volume"=>{let n=v.as_i64().filter(|n|(0..=200).contains(n)).ok_or("Invalid volume")?;unsafe{render::vd_set_setting(30,((n.min(100)*65+50)/100) as i32);render::vd_set_setting(35,n.max(100) as i32)}},
        "music"=>set_num(v,31,60,100)?,"width"=>set_num(v,37,0,100)?,"duck"=>set_bool(v,38)?,"duck-percent"=>set_num(v,39,0,40)?,
        "background"=>set_num(v,46,0,100)?,"reflections"=>set_num(v,51,0,100)?,"bass-focus"=>set_num(v,52,0,100)?,"cal-gearbox"=>set_bool(v,40)?,
        "output"=>{let (stereo,spatial)=match v.as_str(){Some("mono")=>(0,0),Some("stereo")=>(1,0),Some("spatial")=>(1,1),_=>return Err("Invalid output")};unsafe{render::vd_set_setting(36,stereo);render::vd_set_setting(47,spatial)}},
        "spatial"=>{let b=v.as_bool().ok_or("Invalid toggle")?;unsafe{if b{render::vd_set_setting(36,1)}render::vd_set_setting(47,b as i32)}},
        "drive-mode"=>{let n=match v.as_str(){Some("eco")=>0,Some("comfort")=>1,Some("sport")=>2,Some("track")=>4,_=>return Err("Invalid drive mode")};unsafe{render::vd_set_setting(41,n)}},
        "engine-position"=>choice(v,48,&["front","mid","rear"])?,"exhaust-position"=>choice(v,49,&["left","right","dual","center"])?,"spatial-listener"=>choice(v,50,&["driver","passenger","center"])?,
        "manual"=>unsafe{render::vd_set_manual(v.as_bool().ok_or("Invalid manual mode")? as i32)},
        "shift-up"|"shift-down"=>{if unsafe{render::vd_shift(if id=="shift-up"{1}else{-1})}==0{return Err("Shift refused: require manual mode, fresh speed and safe gear/RPM")}},
        "gear-source"=>choice(v,12,&["virtual","real","hybrid"])?,"rpm-source"=>choice(v,11,&["virtual","real"])?,
        "preset"=>{if !safe_engine_change(&parsed(render::status()),&r){return Err("Stop vehicle and engine with fresh speed before selecting a preset")};if !settings::ui_factory_preset(v.as_str().ok_or("Invalid preset")?){return Err("Unknown preset")}},
        _=>return Err("Unknown action"),
    } Ok(())
}
pub fn handle(command:&str)->String{
    if !control_allowed(){return error("Companion car UI disabled") }
    if command=="ui:describe"{return json!({"ui_version":1,"title":"VirtualDrive","icon":"engine","root":"main"}).to_string()}
    if let Some(id)=command.strip_prefix("ui:page:"){return page(id)}
    if let Some(raw)=command.strip_prefix("ui:action:"){return match action(raw){Ok(())=>json!({"ok":true}).to_string(),Err(e)=>error(e)}}
    error("Unknown UI command")
}
