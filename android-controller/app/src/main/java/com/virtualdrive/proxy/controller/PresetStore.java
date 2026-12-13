package com.virtualdrive.proxy.controller;
import java.net.URI;
import java.nio.charset.StandardCharsets;
import java.util.*;
import okhttp3.*;
import org.json.JSONObject;

/** Explicit local dashboard operation. No background service or sensor collection. */
final class PresetStore {
    static final String LIB="custom-engine-library", NAME="custom-engine-name";
    static final Set<String> KEYS=new HashSet<>(Arrays.asList("background-mix-percent", "bass-focus-percent", "cabin-reflections-percent", "cal-gearbox", "coast-load-percent", "downshift-rpm", "drive-mode", "engine-aspiration", "engine-boost-centibar", "engine-boostControl", "engine-bore-mm", "engine-carb", "engine-cycle", "engine-cylinders", "engine-displacement-cc", "engine-exhaust", "engine-filter", "engine-fuel", "engine-gearbox", "engine-insulation", "engine-layout", "engine-pops", "engine-position", "engine-preset", "engine-redline-rpm", "engine-routing", "engine-teeth", "engine-turbo", "exhaust-position", "final-drive-x100", "gain-percent", "keep-combustion", "listener", "mix-bay-percent", "mix-body-percent", "mix-exhaust-percent", "mix-gearbox-percent", "mix-hiss-percent", "mix-intake-percent", "mix-jet-percent", "mix-turbo-percent", "mix-tyres-percent", "mix-wind-percent", "motor-volume-percent", "music-percent", "overboost-percent", "production-gain-percent", "production-music-percent", "production-normalize", "shift-duration-ms", "sound-components", "spatial-listener", "spatial-output", "stereo-output", "stereo-width-percent", "upshift-redline-percent", "virtual-gear-ratios", "virtual-idle-rpm", "wheel-radius-mm"));
    static final Set<String> ENGINE=new HashSet<>(Arrays.asList("engine-aspiration", "engine-boost-centibar", "engine-boostControl", "engine-bore-mm", "engine-carb", "engine-cycle", "engine-cylinders", "engine-displacement-cc", "engine-exhaust", "engine-filter", "engine-fuel", "engine-gearbox", "engine-insulation", "engine-layout", "engine-pops", "engine-preset", "engine-redline-rpm", "engine-routing", "engine-teeth", "engine-turbo"));
    private final OkHttpClient client; private final String url,prefix; final JSONObject values=new JSONObject();
    PresetStore(OkHttpClient client,String endpoint)throws Exception{
        this.client=client;URI u=URI.create(Endpoint.normalize(endpoint));
        if(!Endpoint.privateV4(u.getHost()))throw new IllegalArgumentException("Preset management requires a trusted local IPv4 dashboard");
        url=(u.getScheme().equals("wss")?"https":"http")+"://"+u.getHost()+(u.getPort()==-1?"":":"+u.getPort());
        JSONObject config=request("/config",null);String candidate=null;
        for(Iterator<String> i=config.keys();i.hasNext();){String k=i.next();if(k.startsWith("wasm.")&&k.endsWith("."+LIB)){if(candidate!=null)throw new IllegalStateException("Multiple VirtualDrive hooks; select one on desktop");candidate=k.substring(0,k.length()-LIB.length());}}
        if(candidate==null)throw new IllegalStateException("Upgraded VirtualDrive hook not found");prefix=candidate;
        for(String k:KEYS)if(config.has(prefix+k))values.put(k,config.get(prefix+k));
        for(String k:new String[]{LIB,NAME})if(config.has(prefix+k))values.put(k,config.get(prefix+k));
    }
    JSONObject request(String path,JSONObject body)throws Exception{
        Request.Builder b=new Request.Builder().url(url+path);
        if(body!=null)b.post(RequestBody.create(body.toString(),MediaType.get("application/json; charset=utf-8")));
        try(Response r=client.newCall(b.build()).execute()){if(!r.isSuccessful()||r.body()==null)throw new IllegalStateException("Dashboard HTTP "+r.code());return new JSONObject(r.body().string());}
    }
    void set(String key,Object value)throws Exception{
        if(!KEYS.contains(key)&&!key.equals(LIB)&&!key.equals(NAME))throw new IllegalArgumentException("Unexpected setting");
        JSONObject result=request("/config-entry",new JSONObject().put("key",prefix+key).put("value",value));
        if(!"success".equals(result.optString("status")))throw new IllegalStateException("Dashboard rejected "+key);values.put(key,value);
    }
    JSONObject library()throws Exception{JSONObject l=new JSONObject(values.optString(LIB,"{}"));if(l.length()>32)throw new IllegalStateException("Invalid preset library");for(Iterator<String> i=l.keys();i.hasNext();)if(l.optJSONObject(i.next())==null)throw new IllegalStateException("Invalid preset library");return l;}
    String[] names()throws Exception{ArrayList<String> a=new ArrayList<>();Iterator<String> it=library().keys();while(it.hasNext())a.add(it.next());Collections.sort(a);return a.toArray(new String[0]);}
    void write(JSONObject l)throws Exception{String s=l.toString();if(l.length()>32||s.getBytes(StandardCharsets.UTF_8).length>32768)throw new IllegalArgumentException("Maximum 32 presets / 32 KiB");set(LIB,s);}
    void save(String name)throws Exception{
        if(name.length()<1||name.length()>60||!name.equals(name.trim())||name.chars().anyMatch(c->c<32))throw new IllegalArgumentException("Name must be 1–60 printable characters");
        JSONObject l=library();if(l.has(name))throw new IllegalArgumentException("Name already exists; use a new name");JSONObject snap=new JSONObject();
        for(String k:KEYS)if(values.has(k))snap.put(k,values.get(k));String selected=values.optString(NAME,"");
        if(!selected.isEmpty()){JSONObject active=l.getJSONObject(selected);for(String k:ENGINE)if(active.has(k))snap.put(k,active.get(k));}
        if(!snap.has("engine-preset"))throw new IllegalStateException("No engine configuration");l.put(name,snap);write(l);
    }
    void load(String name)throws Exception{
        JSONObject snap=library().getJSONObject(name);if(!snap.has("engine-preset"))throw new IllegalStateException("Invalid preset");ArrayList<String> keys=new ArrayList<>();for(Iterator<String> i=snap.keys();i.hasNext();){String k=i.next();if(!KEYS.contains(k))throw new IllegalStateException("Invalid preset key");keys.add(k);}Collections.sort(keys);
        // Preserve original settings if a request fails; best effort rollback, no global config changes.
        JSONObject backup=new JSONObject(values.toString());ArrayList<String> written=new ArrayList<>();
        try{set(NAME,"");written.add(NAME);for(String k:keys){set(k,snap.get(k));written.add(k);}set(NAME,name);}
        catch(Exception e){boolean restored=true;Collections.reverse(written);for(String k:written)try{if(backup.has(k))set(k,backup.get(k));}catch(Exception ignored){restored=false;}throw new IllegalStateException("Load stopped; "+(restored?"previous written settings restored":"rollback incomplete; check dashboard"),e);}
    }
    void delete(String name)throws Exception{JSONObject l=library();if(!l.has(name))throw new IllegalArgumentException("Preset not found");if(name.equals(values.optString(NAME,"")))set(NAME,"");l.remove(name);write(l);}
    void factory()throws Exception{set(NAME,"");}
}
