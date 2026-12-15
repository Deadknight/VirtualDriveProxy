package com.virtualdrive.proxy.controller;

import android.app.AlertDialog;
import android.text.InputType;
import android.widget.*;
import android.view.View;
import org.json.*;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.util.*;

/** Explicit, single-flight editor. No HTTP admin fallback and no background polling. */
final class ConfigEditor {
    static final int LIMIT=128*1024, CHUNK=3500;
    static final String LIB="custom-engine-library", NAME="custom-engine-name";
    final MainActivity a;
    final LinkedHashMap<String,JSONObject> fields=new LinkedHashMap<>();
    final LinkedHashMap<String,Object> draft=new LinkedHashMap<>();
    ByteArrayOutputStream download;
    byte[] upload;
    int total, sent;
    boolean busy;
    AlertDialog progress, screen;
    LinearLayout content;
    String group="";
    ConfigEditor(MainActivity a){this.a=a;}
    boolean busy(){return busy;}
    void open(){
        if(busy||!a.authenticated()||!a.hookReady||!a.deferred.controlsReady(a.pending.peekFirst()))return;
        fields.clear();draft.clear();download=new ByteArrayOutputStream();upload=null;total=0;
        begin("Reading module configuration…");a.send("@cfg/open");
    }
    void begin(String message){busy=true;if(screen!=null){screen.dismiss();screen=null;}
        progress=new AlertDialog.Builder(a).setTitle("Engine configuration").setMessage(message).setCancelable(false).create();progress.show();a.controls();}
    void end(){busy=false;if(progress!=null){progress.dismiss();progress=null;}upload=null;download=null;a.controls();}
    void disconnected(){if(progress!=null){progress.dismiss();progress=null;}if(screen!=null){screen.dismiss();screen=null;}busy=false;fields.clear();draft.clear();upload=null;download=null;}
    void failed(String message){if(!busy)return;end();message(message);}
    void message(String msg){if(!a.isFinishing()&&!a.isDestroyed())new AlertDialog.Builder(a).setTitle("Engine configuration").setMessage(msg).setPositiveButton("OK",null).show();}
    void require(boolean ok,String msg)throws Exception{if(!ok)throw new IllegalArgumentException(msg);}
    void reply(String command,JSONObject r){
        if(!busy)return;
        try{
            if(r.has("error")){String err=r.optString("error");end();message("Configuration rejected: "+err+"\nReopen to read the current stored values.");return;}
            if(command.equals("@cfg/open")){
                total=r.getInt("size");require(total>0&&total<=LIMIT,"Invalid schema length");a.send("@cfg/read/0");
            }else if(command.startsWith("@cfg/read/")){
                int offset=r.getInt("offset"), next=r.getInt("next");byte[] chunk=AppWire.unhex(r.getString("data"));
                require(offset==download.size()&&next==offset+chunk.length&&chunk.length>0&&chunk.length<=CHUNK&&next<=total,"Invalid snapshot chunk");
                download.write(chunk);if(next<total){a.send("@cfg/read/"+next);return;}
                JSONObject snapshot=new JSONObject(new String(download.toByteArray(),StandardCharsets.UTF_8));
                require(snapshot.getInt("schema")==1,"Unsupported schema");JSONArray arr=snapshot.getJSONArray("fields");require(arr.length()<=256,"Too many settings");
                fields.clear();draft.clear();for(int i=0;i<arr.length();i++){JSONObject f=arr.getJSONObject(i);String key=f.getString("name");require(!key.equals("app-pairing-key")&&!key.equals("app-config-edit-enabled")&&!fields.containsKey(key),"Invalid field");fields.put(key,f);draft.put(key,f.get("value"));}
                end();show();
            }else if(command.startsWith("@cfg/begin/")||command.startsWith("@cfg/chunk/")){
                require(upload!=null&&r.getInt("received")==sent,"Upload acknowledgement mismatch");
                if(sent==upload.length){a.send("@cfg/save");return;}
                int next=Math.min(upload.length,sent+CHUNK);String hex=AppWire.hex(Arrays.copyOfRange(upload,sent,next));sent=next;a.send("@cfg/chunk/"+hex);
            }else if(command.equals("@cfg/save")){
                require(r.optBoolean("saved"),"Unconfirmed save");String warning=r.optString("warning","");end();fields.clear();draft.clear();
                message(warning.isEmpty()?"Saved permanently. Runtime callbacks completed; some settings may require AA reconnect. Reopen configuration to refresh.":warning);
            }else throw new IllegalArgumentException("Unknown configuration reply");
        }catch(Exception e){end();message("Configuration operation stopped: "+e.getMessage()+". Reload before retrying; if saving, verify stored values.");}
    }
    boolean changed(String k){Object old=fields.get(k).opt("value"), next=draft.get(k); if(old instanceof Number && next instanceof Number)return !String.valueOf(old).equals(String.valueOf(next)); return !Objects.equals(old,next);}
    int count(){int n=0;for(String k:fields.keySet())if(changed(k))n++;return n;}
    String label(String k){return k.replace('-',' ');}
    String summary(Object o){String s=String.valueOf(o);return s.length()>100?s.substring(0,100)+"…":s;}
    void show(){
        if(!a.authenticated()||a.isFinishing()||a.isDestroyed())return;
        LinearLayout layout=a.col();layout.setPadding(a.dp(14),a.dp(10),a.dp(14),a.dp(8));
        layout.addView(a.text("Stored settings, not temporary live overrides. Park before saving. Select a group and tap a setting.",13,MainActivity.MUTED));
        LinkedHashSet<String> set=new LinkedHashSet<>();if(fields.containsKey(LIB)&&fields.containsKey(NAME))set.add("My Garage");for(JSONObject f:fields.values())set.add(f.optString("section","Settings"));
        String[] groups=set.toArray(new String[0]);if(groups.length==0){message("No supported settings declared by this hook.");return;}
        Spinner spinner=new Spinner(a);ArrayAdapter<String> adapter=new ArrayAdapter<>(a,android.R.layout.simple_spinner_item,groups);adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);spinner.setAdapter(adapter);layout.addView(spinner);
        ScrollView scroll=new ScrollView(a);content=a.col();scroll.addView(content);layout.addView(scroll,new LinearLayout.LayoutParams(-1,a.dp(360)));
        int index=Arrays.asList(groups).indexOf(group);if(index<0)index=0;group=groups[index];spinner.setSelection(index);spinner.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){public void onNothingSelected(android.widget.AdapterView<?> p){}public void onItemSelected(android.widget.AdapterView<?> p,View v,int pos,long id){group=groups[pos];render();}});
        screen=new AlertDialog.Builder(a).setTitle("Engine configuration").setView(layout).setNegativeButton("Close",(d,w)->{screen=null;fields.clear();draft.clear();}).setPositiveButton("Save permanently",null).create();
        screen.setOnCancelListener(d->{screen=null;fields.clear();draft.clear();});screen.show();screen.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->confirmSave());render();
    }
    void render(){if(content==null)return;content.removeAllViews();
        content.addView(a.text(count()+" unsaved change(s)",13,MainActivity.ACCENT));
        if(group.equals("My Garage")){garage();return;}
        for(Map.Entry<String,JSONObject> item:fields.entrySet()){
            String k=item.getKey();JSONObject f=item.getValue();if(!group.equals(f.optString("section","Settings"))||k.equals(LIB)||k.equals(NAME))continue;
            content.addView(a.text(label(k)+(changed(k)?" *":""),14,MainActivity.FG));content.addView(a.text(f.optString("description"),12,MainActivity.MUTED));content.addView(a.button(summary(draft.get(k)),()->edit(k)));
        }
    }
    void put(String k,Object v){if(fields.containsKey(k))draft.put(k,v);}
    void edit(String k){JSONObject f=fields.get(k);String type=f.optString("type");Object current=draft.get(k);String title=label(k);
        if(type.equals("boolean")){new AlertDialog.Builder(a).setTitle(title).setSingleChoiceItems(new String[]{"Off","On"},Boolean.parseBoolean(String.valueOf(current))?1:0,(d,i)->{put(k,i==1);d.dismiss();render();}).setNegativeButton("Cancel",null).show();return;}
        if(type.equals("select")||type.equals("multi-select")){
            JSONArray opts=f.optJSONArray("options");if(opts==null){message("No options declared");return;}String[] values=new String[opts.length()];for(int i=0;i<values.length;i++)values[i]=opts.optString(i);
            if(type.equals("select")){new AlertDialog.Builder(a).setTitle(title).setSingleChoiceItems(values,Arrays.asList(values).indexOf(String.valueOf(current)),(d,i)->{put(k,values[i]);d.dismiss();render();}).setNegativeButton("Cancel",null).show();}
            else{Set<String> selected=new HashSet<>(Arrays.asList(String.valueOf(current).split(",")));boolean[] checked=new boolean[values.length];for(int i=0;i<values.length;i++)checked[i]=selected.contains(values[i]);new AlertDialog.Builder(a).setTitle(title).setMultiChoiceItems(values,checked,(d,i,on)->checked[i]=on).setNegativeButton("Cancel",null).setPositiveButton("Apply to draft",(d,w)->{ArrayList<String> picked=new ArrayList<>();for(int i=0;i<values.length;i++)if(checked[i])picked.add(values[i]);put(k,String.join(",",picked));render();}).show();}return;
        }
        EditText input=new EditText(a);input.setText(String.valueOf(current));if(type.equals("integer")||type.equals("float"))input.setInputType(InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_SIGNED|(type.equals("float")?InputType.TYPE_NUMBER_FLAG_DECIMAL:0));else input.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_MULTI_LINE);input.setSelectAllOnFocus(true);
        AlertDialog d=new AlertDialog.Builder(a).setTitle(title).setMessage(f.optString("description")).setView(input).setNegativeButton("Cancel",null).setPositiveButton("Apply to draft",null).create();d.show();d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{try{String s=input.getText().toString();Object value=s;if(type.equals("integer"))value=Long.parseLong(s.trim());else if(type.equals("float")){double n=Double.parseDouble(s.trim());if(!Double.isFinite(n))throw new IllegalArgumentException();value=n;}else if(s.getBytes(StandardCharsets.UTF_8).length>32768||s.indexOf('\0')>=0)throw new IllegalArgumentException();put(k,value);d.dismiss();render();}catch(Exception ex){input.setError("Invalid value");}});
    }
    JSONObject library()throws Exception{JSONObject lib=new JSONObject(String.valueOf(draft.get(LIB)));require(lib.length()<=32,"Preset limit exceeded");return lib;}
    void writeLibrary(JSONObject lib)throws Exception{String raw=lib.toString();require(lib.length()<=32&&raw.getBytes(StandardCharsets.UTF_8).length<=32768,"Maximum 32 presets / 32 KiB");put(LIB,raw);}
    void garage(){
        content.addView(a.text("Active named engine: "+(String.valueOf(draft.get(NAME)).isEmpty()?"Base settings":draft.get(NAME))+"\nEdits to base engine fields are masked by an active named engine. Use Edit as base first to customize it.",13,MainActivity.MUTED));
        content.addView(a.button("Save current draft as new engine",()->{EditText name=new EditText(a);name.setSingleLine(true);name.setHint("My V8 / Sport");new AlertDialog.Builder(a).setTitle("New engine preset").setView(name).setNegativeButton("Cancel",null).setPositiveButton("Add to draft",(d,w)->{try{String n=name.getText().toString().trim();require(!n.isEmpty()&&n.length()<=60&&!n.chars().anyMatch(c->c<32),"Use 1–60 printable characters");JSONObject lib=library();require(!lib.has(n),"Name already exists");JSONObject snap=new JSONObject();for(String k:PresetStore.KEYS)if(fields.containsKey(k))snap.put(k,draft.get(k));String active=String.valueOf(draft.get(NAME));if(!active.isEmpty()){JSONObject old=lib.getJSONObject(active);for(String k:PresetStore.ENGINE)if(old.has(k))snap.put(k,old.get(k));}require(snap.has("engine-preset"),"No engine configuration");lib.put(n,snap);writeLibrary(lib);render();}catch(Exception e){message(e.getMessage());}}).show();}));
        content.addView(a.button("Use base settings (clear selection)",()->{put(NAME,"");render();}));
        try{JSONObject lib=library();ArrayList<String> names=new ArrayList<>();Iterator<String> it=lib.keys();while(it.hasNext())names.add(it.next());Collections.sort(names);for(String n:names){content.addView(a.button(n,()->new AlertDialog.Builder(a).setTitle(n).setItems(new String[]{"Load full preset into draft","Edit as base (customize)","Delete from draft"},(d,i)->{try{JSONObject l=library();if(i==2){l.remove(n);writeLibrary(l);if(n.equals(draft.get(NAME)))put(NAME,"");}else{JSONObject snap=l.getJSONObject(n);Iterator<String> keys=snap.keys();while(keys.hasNext()){String k=keys.next();if(PresetStore.KEYS.contains(k)&&fields.containsKey(k))put(k,snap.get(k));}put(NAME,i==0?n:"");}render();}catch(Exception e){message(e.getMessage());}}).setNegativeButton("Cancel",null).show()));}}
        catch(Exception e){content.addView(a.text("Invalid preset library: "+e.getMessage(),13,MainActivity.WARN));}
    }
    void confirmSave(){if(count()==0){message("No changes to save.");return;}if(!a.authenticated()||!a.deferred.controlsReady(a.pending.peekFirst())){message("Connection busy. Retry after the current command.");return;}
        new AlertDialog.Builder(a).setTitle("Save permanently?").setMessage("Confirm vehicle parked and motor stopped. This saves "+count()+" setting(s) to the paired module. Some settings may require reconnect; no other module or proxy settings are changed.").setNegativeButton("Cancel",null).setPositiveButton("Save",(d,w)->save()).show();}
    void save(){try{require(a.authenticated()&&a.deferred.controlsReady(a.pending.peekFirst()),"Connection busy");JSONArray changes=new JSONArray();for(String k:fields.keySet())if(changed(k))changes.put(new JSONObject().put("name",k).put("expected",fields.get(k).get("value")).put("value",draft.get(k)));upload=changes.toString().getBytes(StandardCharsets.UTF_8);require(upload.length>0&&upload.length<=LIMIT,"Change set too large");sent=0;begin("Saving module settings…");a.send("@cfg/begin/"+upload.length);}catch(Exception e){message(e.getMessage());}}
}
