package com.virtualdrive.proxy.controller;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;
import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;
final class AppWire {
    static final int PORT=24120;
    static final String TOPIC="virtualdrive.control";
    static String hex(byte[] b){StringBuilder s=new StringBuilder(b.length*2);for(byte x:b){s.append(Character.forDigit((x>>>4)&15,16));s.append(Character.forDigit(x&15,16));}return s.toString();}
    static byte[] unhex(String s){if((s.length()&1)!=0)throw new IllegalArgumentException("hex length");byte[] b=new byte[s.length()/2];for(int i=0;i<b.length;i++){int a=Character.digit(s.charAt(2*i),16),c=Character.digit(s.charAt(2*i+1),16);if(a<0||c<0)throw new IllegalArgumentException("hex digit");b[i]=(byte)((a<<4)|c);}return b;}
    static boolean validPairingKey(String s){
        if(s.isEmpty()||s.equals("revoke")||s.getBytes(StandardCharsets.UTF_8).length>1024)return false;
        return s.codePoints().noneMatch(Character::isISOControl) && StandardCharsets.UTF_8.newEncoder().canEncode(s);
    }
    static byte[] pairingSecret(String s){
        if(!validPairingKey(s))throw new IllegalArgumentException("Invalid pairing key");
        if(s.matches("[0-9a-fA-F]{64}"))return unhex(s);
        try{
            MessageDigest digest=MessageDigest.getInstance("SHA-256");
            digest.update("AAP-APP-1 passphrase\0".getBytes(StandardCharsets.UTF_8));
            return digest.digest(s.getBytes(StandardCharsets.UTF_8));
        }catch(java.security.NoSuchAlgorithmException e){throw new IllegalStateException(e);}
    }
    static String mac(byte[] key,String text)throws Exception{Mac m=Mac.getInstance("HmacSHA256");m.init(new SecretKeySpec(key,"HmacSHA256"));return hex(m.doFinal(text.getBytes(StandardCharsets.UTF_8)));}
    static boolean same(String a,String b){return MessageDigest.isEqual(a.getBytes(StandardCharsets.US_ASCII),b.getBytes(StandardCharsets.US_ASCII));}
    static String nonce(){byte[] b=new byte[16];new SecureRandom().nextBytes(b);return hex(b);}
    static String line(InputStream in)throws IOException{ByteArrayOutputStream b=new ByteArrayOutputStream();while(true){int x=in.read();if(x<0)throw new EOFException();if(x==10)return b.toString("US-ASCII");if(b.size()>=32768||x<32||x>126)throw new IOException("invalid frame");b.write(x);}}
    static void write(OutputStream out,String s)throws IOException{out.write((s+"\n").getBytes(StandardCharsets.US_ASCII));out.flush();}
    static String handshake(InputStream in,OutputStream out,byte[] key)throws Exception{
        String phone=nonce();write(out,"HELLO "+phone);String[] a=line(in).split(" ",-1);
        if(a.length!=3||!a[0].equals("AUTH")||!a[1].matches("[a-fA-F0-9]{32}"))throw new IOException("invalid handshake");
        String ctx="AAP-APP-1 "+PORT+" "+TOPIC+" "+phone+" "+a[1];
        if(!same(a[2],mac(key,"server "+ctx)))throw new IOException("pairing rejected");
        write(out,"OK "+mac(key,"client "+ctx));return ctx;
    }
    static String request(InputStream in,OutputStream out,byte[] key,String ctx,long seq,String cmd)throws Exception{
        byte[] bytes=cmd.getBytes(StandardCharsets.UTF_8);if(bytes.length==0||bytes.length>(cmd.startsWith("@cfg/")?8192:256))throw new IOException("command length");
        String body="REQ "+seq+" "+hex(bytes);write(out,body+" "+mac(key,ctx+" "+body));String[] r=line(in).split(" ",-1);
        if(r.length!=4||!r[0].equals("RES")||!r[1].equals(Long.toString(seq))||r[2].length()>24000||!same(r[3],mac(key,ctx+" RES "+r[1]+" "+r[2])))throw new IOException("invalid response");
        return new String(unhex(r[2]),StandardCharsets.UTF_8);
    }
}
