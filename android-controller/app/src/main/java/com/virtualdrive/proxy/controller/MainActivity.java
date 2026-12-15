package com.virtualdrive.proxy.controller;

import android.app.Activity;
import android.app.AlertDialog;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.view.View;
import android.widget.*;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Locale;
import java.util.concurrent.TimeUnit;
import okhttp3.*;
import org.json.JSONObject;

public class MainActivity extends Activity {
    static final int BG=0xff101820, PANEL=0xff1b2934, FG=0xffe5eef2, MUTED=0xffa1bac7, ACCENT=0xff59dac4, WARN=0xffffbd82;
    String queuedShift=null; long queuedShiftAt=0;
    boolean manual=false,hid=false,steering=false,production=false; Button resumeBtn; LinearLayout productionPanel; TextView productionInfo; final java.util.ArrayList<Button> liveButtons=new java.util.ArrayList<>(); int rpmSource=0,gearSource=0;
    Button manualBtn,upBtn,downBtn,rpmBtn,gearBtn,learnUp,learnDown,steerBtn,discoverBtn; TextView vehicleInfo,huInfo;
    @Override public boolean dispatchKeyEvent(android.view.KeyEvent e){
        int code=e.getKeyCode(); int delta=code==android.view.KeyEvent.KEYCODE_F9?1:code==android.view.KeyEvent.KEYCODE_F10?-1:0;
        android.view.InputDevice dev=e.getDevice();
        if(hid&&delta!=0&&dev!=null&&!dev.isVirtual()&&e.isFromSource(android.view.InputDevice.SOURCE_KEYBOARD)&&!(getCurrentFocus() instanceof EditText)&&foreground&&manual&&armed&&gearSource!=1){
            if(e.getAction()==android.view.KeyEvent.ACTION_DOWN&&e.getRepeatCount()==0){String cmd=delta==1?"shift:up":"shift:down";if(pending.isEmpty())send(cmd);else{queuedShift=cmd;queuedShiftAt=SystemClock.elapsedRealtime();}}return true;
        }return super.dispatchKeyEvent(e);
    }
    static final String TOPIC="virtualdrive.control";
    final Handler ui=new Handler(Looper.getMainLooper());
    final OkHttpClient client=new OkHttpClient.Builder().connectTimeout(5,TimeUnit.SECONDS).pingInterval(15,TimeUnit.SECONDS).retryOnConnectionFailure(false).followRedirects(false).followSslRedirects(false).build();
    final ArrayDeque<String> pending=new ArrayDeque<>();
    final PollActionQueue deferred=new PollActionQueue();
    String latestRaw="—";
    ConfigEditor configEditor; Button configButton;
    WebSocket socket; ManualWire manualWire; ReverseLink broker; Button auto;  boolean connected=false, foreground=false, hookReady=false, renderer=false, bench=false, armed=false, mediaReady=false, speedFresh=false, hold=false, dragging=false;
    long waitingSince=0, lastStatus=0; int generation=0;
    EditText pairing; EditText endpoint; TextView link, speed, rpm, gear, mode, details, counts, reason, gainLabel, raw, notice; Button connect, refresh, holdBtn, arm, stop, apply; SeekBar gain;
    final Runnable tick=new Runnable(){public void run(){
        if(!foreground)return;
        long t=SystemClock.elapsedRealtime();
        if(broker!=null&&!connected&&t-waitingSince>15000){
            disconnect("Auto connect timed out. Check key / AA session, or enter proxy IP and Connect manually.");
        } else if(hasTransport() && ((!connected && broker==null && t-waitingSince>12000) || (!pending.isEmpty() && t-waitingSince>("@cfg/save".equals(pending.peekFirst())?60000:pending.peekFirst().startsWith("@cfg/")?15000:5000)))) {
            disconnect("Response timeout. Motor state unknown; reconnect and STOP if needed.");
        } else if(connected && pending.isEmpty() && queuedShift!=null){String cmd=queuedShift;queuedShift=null;if(t-queuedShiftAt<=400&&manual&&armed&&gearSource!=1)send(cmd);}
        else if(connected && pending.isEmpty() && t-lastStatus>=2000) send("status");
        ui.postDelayed(this,100);
    }};
    int dp(float n){return (int)(n*getResources().getDisplayMetrics().density+.5f);}
    TextView text(String t,int sp,int color){TextView v=new TextView(this);v.setText(t);v.setTextSize(sp);v.setTextColor(color);return v;}
    LinearLayout col(){LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.VERTICAL);return l;}
    LinearLayout row(){LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.HORIZONTAL);return l;}
    GradientDrawable bg(int color,int radius){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(radius));return d;}
    LinearLayout section(LinearLayout parent,String title){LinearLayout l=col();l.setPadding(dp(16),dp(14),dp(16),dp(14));l.setBackground(bg(PANEL,16));LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);lp.topMargin=dp(12);parent.addView(l,lp);if(!title.isEmpty()){TextView v=text(title,16,FG);v.setTypeface(null,Typeface.BOLD);l.addView(v);}return l;}
    Button button(String s,Runnable r){Button b=new Button(this);b.setText(s);b.setAllCaps(false);b.setOnClickListener(v->r.run());return b;}
    void equal(LinearLayout row,View child){row.addView(child,new LinearLayout.LayoutParams(0,-2,1));}
    TextView metric(LinearLayout row,String title,String unit){LinearLayout c=col();equal(row,c);c.addView(text(title,12,MUTED));TextView v=text("—",28,FG);v.setTypeface(null,Typeface.BOLD);c.addView(v);c.addView(text(unit,12,MUTED));return v;}
    @Override public void onCreate(Bundle savedInstanceState){super.onCreate(savedInstanceState);
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setBackgroundColor(BG);
        LinearLayout root=col();root.setPadding(dp(18),dp(18),dp(18),dp(24));scroll.addView(root);setContentView(scroll);
        scroll.setOnApplyWindowInsetsListener((v,in)->{v.setPadding(in.getSystemWindowInsetLeft(),in.getSystemWindowInsetTop(),in.getSystemWindowInsetRight(),in.getSystemWindowInsetBottom());return in;});
        TextView h=text("VirtualDrive Proxy",28,ACCENT);h.setTypeface(null,Typeface.BOLD);root.addView(h);root.addView(text("WASM controller  •  v0.3.3",13,MUTED));
        notice=text("Production control / stationary lab bench. No audio is generated on this phone.",14,WARN);root.addView(notice);
        LinearLayout c=section(root,"Proxy connection");endpoint=new EditText(this);endpoint.setSingleLine(true);endpoint.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_URI);endpoint.setHint("192.168.x.x or wss://host/ws");endpoint.setText(getPreferences(MODE_PRIVATE).getString("endpoint",""));c.addView(endpoint);
        pairing=new EditText(this);pairing.setSingleLine(true);pairing.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);pairing.setHint("Pairing key (custom or 64 hex)");pairing.setText(getPreferences(MODE_PRIVATE).getString("app-key",""));c.addView(pairing);
        LinearLayout cr=row();c.addView(cr);connect=button("Connect",()->{if(hasTransport())disconnect("Disconnected by user. Proxy lease may remain active.");else connect();});equal(cr,connect);refresh=button("Refresh",()->send("status"));equal(cr,refresh);link=text("Disconnected",14,MUTED);c.addView(link);auto=button("Auto connect (no IP)",()->openReverse(false));c.addView(auto);
        LinearLayout dash=section(root,"Vehicle telemetry");LinearLayout m=row();dash.addView(m);speed=metric(m,"SPEED","km/h");rpm=metric(m,"RPM","rev/min");gear=metric(m,"GEAR","virtual");mode=text("Hook not connected",14,ACCENT);dash.addView(mode);details=text("Media / focus / sensor: unknown",13,MUTED);dash.addView(details);counts=text("PCM packets: —",13,MUTED);dash.addView(counts);
        LinearLayout mix=section(root,"Motor gain");gainLabel=text("18% (0–25% lab range)",18,ACCENT);mix.addView(gainLabel);gain=new SeekBar(this);gain.setMax(25);gain.setProgress(18);mix.addView(gain);gain.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){public void onStartTrackingTouch(SeekBar s){dragging=true;}public void onStopTrackingTouch(SeekBar s){dragging=false;}public void onProgressChanged(SeekBar s,int n,boolean user){if(user)gainDirty=true;gainLabel.setText(n+"% (0–25% lab range)");}});apply=button("Apply motor gain",()->send("gain:"+gain.getProgress()));mix.addView(apply);mix.addView(text("Changes motor contribution only, not music volume. Apply explicitly.",12,MUTED));
        productionPanel=section(root,"Production audio / transmission");productionInfo=text("Waiting for production status",13,MUTED);productionPanel.addView(productionInfo);
        resumeBtn=button("Resume production",()->send("resume"));productionPanel.addView(resumeBtn);
        liveSetting("Production gain", "gain",0,65,40);liveSetting("Original music", "music",60,100,100);liveSetting("Overboost", "overboost",100,200,100);liveSetting("Stereo (0 off / 1 on)", "stereo",0,1,0);liveSetting("Stereo width", "width",0,100,65);liveSetting("Notification duck (0 off / 1 on)", "duck",0,1,1);liveSetting("Duck level", "duck-percent",0,40,20);liveSetting("CAL gearbox (0 legacy / 1 CAL)", "cal-gearbox",0,1,0);liveSetting("Shift duration (ms)", "shift-ms",100,1200,280);
        liveSetting("Background mix", "background",0,100,100);liveSetting("Spatial (0 off / 1 on)","spatial",0,1,0);liveSetting("Engine placement (0 front / 1 mid / 2 rear)","engine-position",0,2,0);liveSetting("Exhaust (0 left / 1 right / 2 dual / 3 center)","exhaust-position",0,3,2);liveSetting("Listener (0 driver / 1 passenger / 2 center)","spatial-listener",0,2,2);liveSetting("Cabin reflections","reflections",0,100,35);liveSetting("Bass focus","bass-focus",0,100,80);
        for(int d:new int[]{0,1,2,4}){final int drive=d;Button driveButton=button(new String[]{"Eco","Comfort","Sport","Manual","Track"}[d],()->send("audio:drive-mode:"+drive));liveButtons.add(driveButton);productionPanel.addView(driveButton);}
        productionPanel.addView(text("Live overrides require explicit production-local-control in a trusted lab. Use Engine configuration for persistent settings.",12,MUTED));
        LinearLayout garage=section(root,"Engine configuration / My Garage");
        garage.addView(text("All declared settings and saved engine presets via the authenticated connection. Edit while parked. Live controls above are temporary; saved settings below are persistent.",13,MUTED));
        configEditor=new ConfigEditor(this);
        configButton=button("Open configuration / My Garage",()->configEditor.open());garage.addView(configButton);
        LinearLayout ctrl=section(root,"Lab controls");holdBtn=button("Hold last speed (60 s)",()->confirm("Hold last speed?","Only for stationary DHU. Requires recent valid speed.","hold-bench"));ctrl.addView(holdBtn);arm=button("Start motor / arm (60 s)",()->confirm("Arm mixer?","Confirm that the vehicle is stationary or DHU is in use. Audio packets will be modified only if the proxy accepts this request.","arm-bench"));ctrl.addView(arm);stop=button("STOP MOTOR",()->send("stop"));stop.setTextColor(WARN);ctrl.addView(stop);reason=text("No hook response yet.",14,MUTED);ctrl.addView(reason);
        LinearLayout inputs=section(root,"Vehicle inputs / virtual shifting");vehicleInfo=text("Waiting for raw SDR and sensors",13,MUTED);inputs.addView(vehicleInfo);huInfo=text("HU sensor diagnostics: waiting for proxy",13,MUTED);inputs.addView(huInfo);
        discoverBtn=button("Read SDR capabilities",()->send("discover"));inputs.addView(discoverBtn);
        manualBtn=button("Switch to Manual",()->send(manual?"manual:off":"manual:on"));inputs.addView(manualBtn);
        LinearLayout sr=row();inputs.addView(sr);downBtn=button("− Gear",()->send("shift:down"));upBtn=button("+ Gear",()->send("shift:up"));equal(sr,downBtn);equal(sr,upBtn);
        rpmBtn=button("RPM source: Virtual",()->send(rpmSource==0?"rpm-source:real":"rpm-source:virtual"));inputs.addView(rpmBtn);
        gearBtn=button("Gear source: Virtual",()->send(gearSource==0?"gear-source:hybrid":gearSource==2?"gear-source:real":"gear-source:virtual"));inputs.addView(gearBtn);
        Switch hidSwitch=new Switch(this);hidSwitch.setText("Bluetooth HID shifter (F9/F10 • foreground)");hid=getPreferences(MODE_PRIVATE).getBoolean("hid-shifter",false);hidSwitch.setChecked(hid);hidSwitch.setOnCheckedChangeListener((v,on)->{hid=on;getPreferences(MODE_PRIVATE).edit().putBoolean("hid-shifter",on).apply();});inputs.addView(hidSwitch);
        learnUp=button("Learn upshift (media key)",()->send("learn:up"));learnDown=button("Learn downshift (media key)",()->send("learn:down"));inputs.addView(learnUp);inputs.addView(learnDown);
        steerBtn=button("Enable steering override (lab)",()->{if(steering)send("steering:off");else confirm("Override learned media keys?","Short presses will shift instead of controlling music while the mixer is armed in Manual mode. Stationary lab only.","steering:on");});inputs.addView(steerBtn);
        inputs.addView(text("Only advertised media keys 87–90; no volume, phone, voice or navigation keys. Learning does not intercept.",12,MUTED));
        LinearLayout diag=section(root,"Diagnostics");diag.addView(button("Show latest response",()->{if(raw!=null)setTextIfChanged(raw,latestRaw);}));raw=text("Tap Show latest response for a snapshot.",12,MUTED);raw.setTypeface(Typeface.MONOSPACE);raw.setTextIsSelectable(true);diag.addView(raw);diag.addView(text("Snapshots do not redraw during telemetry polling. Preset and detailed settings are available in Engine configuration.",12,MUTED));
        controls();
    }
    void presetRead(){
        String address=endpoint.getText().toString();new Thread(()->{try{PresetStore store=new PresetStore(client,address);String[] names=store.names();ui.post(()->{if(isFinishing()||isDestroyed())return;ArrayList<String> options=new ArrayList<>();options.add("Save current engine as new");options.add("Use current dashboard engine settings");for(String name:names)options.add(name);new AlertDialog.Builder(this).setTitle("Custom engine garage").setItems(options.toArray(new String[0]),(d,i)->{if(i==0){EditText name=new EditText(this);name.setSingleLine(true);name.setHint("My V8 / Sport");new AlertDialog.Builder(this).setTitle("Save new preset").setView(name).setNegativeButton("Cancel",null).setPositiveButton("Save",(x,y)->presetWrite(address,"save",name.getText().toString().trim())).show();}else if(i==1){presetWrite(address,"factory","");}else{String n=names[i-2];new AlertDialog.Builder(this).setTitle(n).setItems(new String[]{"Load full preset","Delete preset"},(x,y)->{if(y==0)presetWrite(address,"load",n);else new AlertDialog.Builder(this).setTitle("Delete "+n+"?").setNegativeButton("Cancel",null).setPositiveButton("Delete",(a,b)->presetWrite(address,"delete",n)).show();}).show();}}).setNegativeButton("Close",null).show();});}catch(Exception e){presetMessage(e.getMessage());}}).start();
    }
    void presetWrite(String address,String action,String name){new Thread(()->{try{PresetStore store=new PresetStore(client,address);switch(action){case "save":store.save(name);break;case "load":store.load(name);break;case "delete":store.delete(name);break;case "factory":store.factory();break;default:throw new IllegalArgumentException("Unknown operation");}presetMessage("Preset operation complete");}catch(Exception e){presetMessage(e.getMessage());}}).start();}
    void presetMessage(String message){ui.post(()->{if(!isFinishing()&&!isDestroyed())new AlertDialog.Builder(this).setTitle("Custom engine garage").setMessage(message==null?"Operation failed":message).setPositiveButton("OK",null).show();});}
    void liveSetting(String title,String key,int min,int max,int initial){TextView label=text(title+": "+initial,14,FG);productionPanel.addView(label);SeekBar bar=new SeekBar(this);bar.setMax(max-min);bar.setProgress(initial-min);productionPanel.addView(bar);bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){public void onStartTrackingTouch(SeekBar b){}public void onStopTrackingTouch(SeekBar b){}public void onProgressChanged(SeekBar b,int n,boolean user){label.setText(title+": "+(n+min));}});Button apply=button("Apply "+title,()->send("audio:"+key+":"+(bar.getProgress()+min)));liveButtons.add(apply);productionPanel.addView(apply);}
    void confirm(String title,String msg,String cmd){new AlertDialog.Builder(this).setTitle(title).setMessage(msg).setNegativeButton("Cancel",null).setPositiveButton("Confirm",(d,w)->send(cmd)).show();}
    boolean hasTransport(){return socket!=null||broker!=null;}
    void openReverse(boolean silent){
        if(!foreground||hasTransport())return;
        final String key=pairing.getText().toString().trim();
        if(!AppWire.validPairingKey(key)){if(!silent)link.setText("Enter a pairing key (max 1024 UTF-8 bytes; revoke is reserved).");return;}
        getPreferences(MODE_PRIVATE).edit().putString("app-key",key).apply();
        final int g=++generation;
        ReverseLink candidate=new ReverseLink(key,new ReverseLink.Listener(){
            public void ready(){if(g!=generation)return;connected=true;link.setText("Reverse channel authenticated • checking hook");send("status");controls();}
            public void response(String command,String payload){if(g!=generation)return;try{JSONObject e=new JSONObject();e.put("type","event");e.put("topic",TOPIC);e.put("payload",payload);receive(e.toString(),command);}catch(Exception ex){disconnect("Invalid reverse reply");}}
            public void failed(String why){if(g==generation){disconnect(why);int retryGeneration=generation;ui.postDelayed(()->{if(foreground&&generation==retryGeneration&&!hasTransport())openReverse(true);},1500);}}
        });
        broker=candidate;waitingSince=SystemClock.elapsedRealtime();
        if(!candidate.connect()){broker=null;candidate.close();if(!silent)link.setText("No reverse listener. Check pairing key / port.");}
        else link.setText("Waiting for aa-proxy on port 24120…");controls();
    }
    boolean authenticated(){return connected&&(broker!=null||(manualWire!=null&&manualWire.ready()));}
    void connect(){
        final String url;try{url=Endpoint.normalize(endpoint.getText().toString());}catch(Exception e){link.setText(e.getMessage());return;}
        final String key=pairing.getText().toString().trim();
        if(!AppWire.validPairingKey(key)){link.setText("Enter the same pairing key as the WASM dashboard.");return;}
        if(url.startsWith("ws://")){new AlertDialog.Builder(this).setTitle("Trusted local network only").setMessage("Commands and replies are HMAC authenticated but not encrypted. Use your trusted local network and a strong pairing key.").setNegativeButton("Cancel",null).setPositiveButton("Connect",(d,w)->open(url,key)).show();}else open(url,key);
    }
    void open(String url,String key){
        if(!foreground || hasTransport())return;
        getPreferences(MODE_PRIVATE).edit().putString("endpoint",url).putString("app-key",key).apply();endpoint.setText(url);
        final int g=++generation;waitingSince=SystemClock.elapsedRealtime();link.setText("Connecting / authenticating…");
        final ManualWire wire=new ManualWire(key);manualWire=wire;
        try{socket=client.newWebSocket(new Request.Builder().url(url+"/app-services").build(),new WebSocketListener(){
            @Override public void onOpen(WebSocket ws,Response response){ui.post(()->{if(g!=generation)return;if(!ws.send(wire.hello()))disconnect("Pairing handshake send failed.");});}
            @Override public void onMessage(WebSocket ws,String msg){ui.post(()->{
                if(g!=generation)return;
                try{
                    if(wire.awaitingChallenge()){if(!ws.send(wire.authenticate(msg)))throw new java.io.IOException("Pairing send failed");return;}
                    if(!wire.ready()){wire.confirmReady(msg);connected=true;link.setText("Manual • authenticated • checking hook");send("status");controls();return;}
                    String reply=wire.response(msg);String cmd=pending.peekFirst();if(cmd==null)throw new java.io.IOException("Unsolicited reply");
                    JSONObject e=new JSONObject();e.put("type","event");e.put("topic",TOPIC);e.put("payload",reply);receive(e.toString(),cmd);
                }catch(Exception ex){disconnect("Authenticated channel rejected: "+ex.getMessage());}
            });}
            @Override public void onClosing(WebSocket ws,int code,String why){ws.close(1000,null);ui.post(()->{if(g==generation)disconnect(connected?"Socket closed. Motor state unknown.":"Pairing failed: check key, loaded WASM service and proxy version.");});}
            @Override public void onFailure(WebSocket ws,Throwable t,Response response){ui.post(()->{if(g==generation)disconnect(response!=null?"Connection failed (HTTP "+response.code()+"). Check AAP update / service.":"Connection failed: check proxy address and network.");});}
        });}catch(Exception e){disconnect("Invalid connection: "+e.getMessage());}controls();
    }
    void send(String cmd){
        if(!connected||!hasTransport())return;
        if(!authenticated())return;
        if(cmd.equals("stop")&&!(hookReady&&renderer))return;
        if(cmd.equals("arm-bench")&&!(hookReady&&renderer&&bench&&mediaReady&&(speedFresh||hold)))return;
        if(cmd.equals("hold-bench")&&!(hookReady&&renderer&&bench))return;
        if(cmd.startsWith("gain:")&&!(hookReady&&renderer&&!production))return;
        if((cmd.startsWith("audio:")||cmd.equals("resume"))&&!(hookReady&&production&&authenticated()))return;
        if(!pending.isEmpty()){
            if(hookReady&&deferred.offer(pending.peekFirst(),cmd)){controls();}
            return;
        }
        try{if(pending.isEmpty())waitingSince=SystemClock.elapsedRealtime();pending.add(cmd);if(!(broker!=null?broker.send(cmd):socket.send(manualWire.request(cmd))))disconnect("Send failed. Motor state unknown.");else controls();}catch(Exception e){disconnect("Send failed. Motor state unknown.");}
    }
    void receive(String msg){receive(msg,null);}
    void receive(String msg,String correlated){
        try{JSONObject e=new JSONObject(msg);if(e.optString("type").equals("error")){disconnect("Proxy error: "+e.optString("message"));return;}if(!e.optString("type").equals("event")||!e.optString("topic").equals(TOPIC)||pending.isEmpty())return;
            Object payload=e.opt("payload");if(!(payload instanceof String))throw new IllegalArgumentException("payload must be a JSON string");JSONObject r=new JSONObject((String)payload);String cmd;if(correlated!=null){if(!pending.removeFirstOccurrence(correlated))return;cmd=correlated;}else cmd=pending.removeFirst();waitingSince=SystemClock.elapsedRealtime();lastStatus=waitingSince;
            if(cmd.startsWith("@cfg/")){
                if(configEditor!=null)configEditor.reply(cmd,r);
                controls();return;
            }
            if(r.has("error")){reason.setText("Rejected: "+r.optString("error"));latestRaw=r.toString(2);if(configEditor!=null)configEditor.failed("Status rejected; reopen configuration.");String waitingAction=deferred.take();if(cmd.equals("stop")||"stop".equals(waitingAction)){disconnect("STOP unconfirmed. Reconnect and try again.");return;}controls();return;}
            String kind=r.optString("mode");if(!kind.equals("observe-only")&&!kind.equals("revforge-bench")&&!kind.equals("revforge-production"))throw new IllegalArgumentException("Unexpected hook response");
            if(!r.has("armed")||!(r.opt("armed") instanceof Boolean))throw new IllegalArgumentException("Missing armed state");
            hookReady=true;production=kind.equals("revforge-production");renderer=production||kind.equals("revforge-bench");bench=r.optBoolean("bench_enabled");armed=r.optBoolean("armed");mediaReady=r.optBoolean("started")&&r.optBoolean("focus")&&r.optInt("media_channel",-1)>=0;speedFresh=r.optBoolean("speed_fresh");hold=r.optBoolean("bench_hold");
            setTextIfChanged(speed,renderer&& (speedFresh||hold) ? num(r,"speed_kph",1):"—");setTextIfChanged(rpm,renderer&&armed?num(r,"rpm",0):"—");setTextIfChanged(gear,renderer&&armed?num(r,"gear",0):"—");
            JSONObject run=r.optJSONObject("runtime"),motion=r.optJSONObject("motion_diag");setTextIfChanged(mode,production?(run==null?"Production":run.optString("state","Production")):renderer?(armed?"ARMED • lab lease":"Revforge • stopped / unarmed"):"Probe • observe only");setTextIfChanged(productionInfo,run==null?"No runtime status":("Actual gain "+run.optInt("production_gain")+"% | Boost "+run.optInt("overboost_percent")+"% | Stereo "+run.optBoolean("stereo_active")+" | Width "+run.optInt("stereo_width_percent")+"%\nProfile: "+r.optString("vehicle_profile")+" | Motion: "+(motion==null?"—":motion.optString("motion_state"))+" | Gearbox: "+(motion!=null&&motion.optBoolean("cal_gearbox")?"CAL":"Legacy")));
            setTextIfChanged(link,(broker!=null?"Auto • authenticated • ":"Manual • authenticated • ")+kind);setTextIfChanged(details,renderer?"PCM "+r.optInt("rate")+" Hz / "+r.optInt("channels")+" ch  •  media "+(mediaReady?"ready":"not ready")+"\nSensor "+(speedFresh?"fresh":hold?"held":"stale")+"  •  bench "+(bench?"enabled":"disabled"):"Probe sensor channel: "+r.optString("context_sensor","—")+"  •  audio channels: "+r.optString("context_audio","—"));
            setTextIfChanged(counts,renderer?"Observed "+r.optLong("observed")+"  •  mixed "+r.optLong("mixed")+"  •  skipped "+r.optLong("skipped"):"HU "+r.optLong("hu_packets")+"  •  MD "+r.optLong("md_packets")+"  •  candidates "+r.optLong("data_candidates"));
            if(!dragging && renderer && r.has("gain")) { /* Preserve un-applied slider edits during status polls. */ if(cmd.startsWith("gain:")||!gainDirty){int value=Math.max(0,Math.min(25,r.optInt("gain",18)));if(gain.getProgress()!=value)gain.setProgress(value);}if(cmd.startsWith("gain:"))gainDirty=false; }
            manual=r.optBoolean("manual");rpmSource=r.optInt("rpm_source");gearSource=r.optInt("gear_source");JSONObject v=r.optJSONObject("vehicle"),st=r.optJSONObject("steering");steering=st!=null&&st.optBoolean("enabled");
            setTextIfChanged(vehicleInfo,v==null?"Host does not expose raw vehicle data yet":"SDR: "+v.optInt("sdr_bytes")+" bytes  • Sensors "+v.optString("sensor_channels")+"\nRequested "+v.optString("requested")+"\nKeys "+v.optString("input_channels")+"\nSamples "+v.optString("samples")+"\nLast key "+v.optString("last_key")+(st==null?"":"\nMapping "+st.toString()));
            setTextIfChanged(huInfo,sensorSummary(r.optJSONObject("sensor_diag"),motion));
            setTextIfChanged(reason,r.optString("reason",kind.equals("observe-only")?"No audio modification in probe mode.":"—"));latestRaw=r.toString(2);
            String action=deferred.take();if(action!=null&&authenticated()&&pending.isEmpty())send(action);controls();
        }catch(Exception ex){disconnect("Invalid hook response. Motor state unknown.");}
    }
    String sensorSummary(JSONObject d,JSONObject m){
        if(d==null)return "HU sensor diagnostics: update the WASM hook";
        JSONObject meters=d.optJSONObject("meters");StringBuilder b=new StringBuilder("HU sensors (no phone sensor service)\n");
        int[] ids={3,1,19,20,2,7,14,21};String[] names={"Speed","GPS","Accelerometer","Gyroscope","Compass","Parking brake","Wheel/steering","GPS satellites"};
        for(int i=0;i<ids.length;i++){org.json.JSONArray a=meters==null?null:meters.optJSONArray(Integer.toString(ids[i]));b.append(names[i]).append(": ");if(a==null||a.optLong(0)==0)b.append("not received");else if(a.optLong(2,-1)<0)b.append("invalid / reset");else b.append(String.format(Locale.US,"%d samples • %.1f Hz • %d ms",a.optLong(0),a.optDouble(3),a.optLong(2)));b.append('\n');}
        b.append("Auto axis: ").append(d.optInt("auto_axis")).append(" | confidence: ").append(num(d,"confidence",2)).append(" | active: ").append(m!=null&&m.optBoolean("hu_imu_used"));return b.toString();
    }
    boolean gainDirty=false;
    String num(JSONObject r,String key,int digits){double v=r.optDouble(key,Double.NaN);return Double.isFinite(v)?String.format(Locale.US,"%."+digits+"f",v):"—";}
    static void setTextIfChanged(TextView v,String text){if(!android.text.TextUtils.equals(v.getText(),text))v.setText(text);}
    static void setEnabledIfChanged(View v,boolean enabled){if(v.isEnabled()!=enabled)v.setEnabled(enabled);}
    void controls(){boolean idle=authenticated()&&deferred.controlsReady(pending.peekFirst());if(configButton!=null)setEnabledIfChanged(configButton,idle&&hookReady&&(configEditor==null||!configEditor.busy()));setEnabledIfChanged(resumeBtn,idle&&production&&authenticated());for(Button b:liveButtons)setEnabledIfChanged(b,idle&&production&&authenticated());if(!connected)setTextIfChanged(productionInfo,"Connect with your pairing key to enable controls.");else if(!hookReady)setTextIfChanged(productionInfo,"Waiting for WASM hook status.");else if(!production)setTextIfChanged(productionInfo,"Production disabled. Enable production-enabled in WASM settings and reconnect AA if needed.");
        setEnabledIfChanged(discoverBtn,idle&&hookReady);setEnabledIfChanged(manualBtn,idle&&renderer);setTextIfChanged(manualBtn,manual?"Switch to Auto":"Switch to Manual");setEnabledIfChanged(upBtn,idle&&renderer&&armed&&manual&&gearSource!=1);setEnabledIfChanged(downBtn,upBtn.isEnabled());setEnabledIfChanged(rpmBtn,idle&&renderer);setEnabledIfChanged(gearBtn,idle&&renderer);setTextIfChanged(rpmBtn,"RPM source: "+(rpmSource==1?"Real (fresh)":"Virtual"));setTextIfChanged(gearBtn,"Gear source: "+(gearSource==1?"Real (1–6, fresh)":gearSource==2?"Hybrid P/N/R/D":"Virtual"));setEnabledIfChanged(learnUp,idle&&renderer);setEnabledIfChanged(learnDown,idle&&renderer);setEnabledIfChanged(steerBtn,idle&&renderer);setTextIfChanged(steerBtn,steering?"Disable steering override":"Enable steering override (lab)");setTextIfChanged(connect,!hasTransport()?"Connect manually":"Disconnect");setEnabledIfChanged(endpoint,!hasTransport());setEnabledIfChanged(auto,!hasTransport());setEnabledIfChanged(pairing,!hasTransport());setEnabledIfChanged(refresh,idle);setEnabledIfChanged(gain,hookReady&&renderer&&!production);setEnabledIfChanged(apply,idle&&hookReady&&renderer&&!production);setEnabledIfChanged(holdBtn,idle&&hookReady&&renderer&&bench&&!production);setEnabledIfChanged(arm,idle&&hookReady&&renderer&&bench&&!production&&mediaReady&&(speedFresh||hold));setEnabledIfChanged(stop,authenticated()&&hookReady&&renderer&&deferred.stopReady(pending.peekFirst()));}
    void disconnect(String why){if(configEditor!=null)configEditor.disconnected();++generation;WebSocket old=socket;socket=null;manualWire=null;ReverseLink oldBroker=broker;broker=null;if(oldBroker!=null)oldBroker.close();connected=false;pending.clear();deferred.clear();latestRaw="—";queuedShift=null;if(old!=null)old.cancel();hookReady=renderer=production=bench=armed=mediaReady=speedFresh=hold=manual=steering=false;vehicleInfo.setText("Disconnected");huInfo.setText("HU sensor diagnostics: disconnected");gainDirty=false;link.setText(why);speed.setText("—");rpm.setText("—");gear.setText("—");mode.setText("Hook disconnected • state unknown");details.setText("Media / focus / sensor: unknown");counts.setText("PCM packets: —");reason.setText("No confirmed live state. A remote bench lease can persist up to 60 s.");raw.setText("—");controls();}
    @Override protected void onStart(){super.onStart();foreground=true;ui.post(tick);if(!hasTransport()&&endpoint.getText().toString().trim().isEmpty())openReverse(true);}
    @Override protected void onStop(){foreground=false;ui.removeCallbacks(tick);if(hasTransport())disconnect("Controller left foreground. Remote lease may remain active.");super.onStop();}
    @Override protected void onDestroy(){ui.removeCallbacksAndMessages(null);if(socket!=null)socket.cancel();if(broker!=null)broker.close();client.dispatcher().executorService().shutdown();client.connectionPool().evictAll();super.onDestroy();}
}
