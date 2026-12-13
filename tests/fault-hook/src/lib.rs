wit_bindgen::generate!({path:"../../wit",world:"packet-hook"});
use aa::packet::types::ProxyType;
struct Fault;
impl Guest for Fault {
    fn on_create(){}
    fn on_destroy(){}
    fn custom_configs()->Vec<CustomConfigSection>{vec![]}
    fn on_config_changed(_:String,_:String){}
    fn modify_packet(_:ModifyContext,pkt:Packet,_:ConfigView)->Decision {
        if matches!(pkt.proxy_type,ProxyType::HeadUnit)&&pkt.channel!=0&&pkt.message_id==0&&(pkt.packet_flags&3)==3 {panic!("intentional lab fault");}
        Decision::Forward
    }
    fn ws_script_handler(_:String,_:String)->String {String::new()}
}
export!(Fault);
