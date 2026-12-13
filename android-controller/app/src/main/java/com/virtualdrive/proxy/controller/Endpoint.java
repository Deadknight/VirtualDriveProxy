package com.virtualdrive.proxy.controller;
import java.net.URI;
import java.util.Locale;
final class Endpoint {
    // No DNS for cleartext. Allow explicitly entered private IPv4, emulator and loopback only.
    static String normalize(String input) {
        String s=input.trim();
        if (!s.contains("://")) s="ws://"+s;
        URI u=URI.create(s);
        String scheme=u.getScheme().toLowerCase(Locale.ROOT);
        if(scheme.equals("http")) scheme="ws";
        if(scheme.equals("https")) scheme="wss";
        String host=u.getHost();
        if ((!scheme.equals("ws") && !scheme.equals("wss")) || host==null || u.getRawUserInfo()!=null || u.getRawQuery()!=null || u.getRawFragment()!=null || u.getPort()>65535 || u.getPort()==0) throw new IllegalArgumentException("Enter a trusted proxy address (no credentials/query).");
        String path=u.getRawPath();
        if(path!=null && !path.isEmpty() && !path.equals("/") && !path.equals("/ws")) throw new IllegalArgumentException("Use the dashboard address or /ws.");
        if(scheme.equals("ws") && !privateV4(host)) throw new IllegalArgumentException("Cleartext requires a private IPv4 address; otherwise use wss://.");
        return scheme+"://"+host+(u.getPort()==-1?"":":"+u.getPort())+"/ws";
    }
    static boolean privateV4(String host) {
        String[] parts=host.split("\\.",-1); if(parts.length!=4) return false;
        int[] v=new int[4];
        for(int i=0;i<4;i++){if(!parts[i].matches("0|[1-9][0-9]{0,2}"))return false;v[i]=Integer.parseInt(parts[i]);if(v[i]>255)return false;}
        return v[0]==10 || v[0]==127 || (v[0]==172 && v[1]>=16 && v[1]<=31) || (v[0]==192 && v[1]==168) || (v[0]==169 && v[1]==254);
    }
}
