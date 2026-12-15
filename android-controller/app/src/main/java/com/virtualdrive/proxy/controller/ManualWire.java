package com.virtualdrive.proxy.controller;

import java.io.IOException;
import java.nio.charset.StandardCharsets;

/** One authenticated, ordered session; used on the activity UI thread. */
final class ManualWire {
    private final byte[] key;
    private final String phone;
    private String context;
    private int phase;
    private long seq=1;
    private boolean waiting;
    ManualWire(String secret) { this(AppWire.pairingSecret(secret), AppWire.nonce()); }
    ManualWire(byte[] key, String nonce) { this.key=key.clone(); this.phone=nonce; }
    String hello(){return "HELLO "+AppWire.PORT+" "+AppWire.TOPIC+" "+phone;}
    String authenticate(String frame)throws Exception{
        if(phase!=0)throw new IOException("Unexpected auth frame");
        String[] a=frame.split(" ",-1);
        if(a.length!=3||!a[0].equals("AUTH")||!a[1].matches("[a-fA-F0-9]{32}"))throw new IOException("Invalid server challenge");
        String ctx="AAP-APP-WS-1 "+AppWire.PORT+" "+AppWire.TOPIC+" "+phone+" "+a[1];
        if(!AppWire.same(a[2],AppWire.mac(key,"server "+ctx)))throw new IOException("Pairing key rejected");
        context=ctx;phase=1;
        return "OK "+AppWire.mac(key,"client "+context);
    }
    void confirmReady(String frame)throws Exception{
        if(phase!=1||!AppWire.same(frame,"READY "+AppWire.mac(key,"ready "+context)))throw new IOException("Host did not authenticate session");
        phase=2;
    }
    boolean awaitingChallenge(){return phase==0;}
    boolean ready(){return phase==2;}
    String request(String cmd)throws Exception{
        byte[] bytes=cmd.getBytes(StandardCharsets.UTF_8);
        if(!ready()||waiting||bytes.length==0||bytes.length>(cmd.startsWith("@cfg/")?8192:256)||seq==Long.MAX_VALUE)throw new IOException("Invalid command state");
        String body="REQ "+seq+" "+AppWire.hex(bytes);
        String frame=body+" "+AppWire.mac(key,context+" "+body);
        waiting=true;return frame;
    }
    String response(String frame)throws Exception{
        if(!ready()||!waiting||frame.length()>32768)throw new IOException("Unexpected response");
        String[] r=frame.split(" ",-1);
        if(r.length!=4||!r[0].equals("RES")||!r[1].equals(Long.toString(seq))||r[2].length()>24000||!AppWire.same(r[3],AppWire.mac(key,context+" RES "+r[1]+" "+r[2])))throw new IOException("Invalid response authentication");
        String reply=new String(AppWire.unhex(r[2]),StandardCharsets.UTF_8);
        seq++;waiting=false;return reply;
    }
}
