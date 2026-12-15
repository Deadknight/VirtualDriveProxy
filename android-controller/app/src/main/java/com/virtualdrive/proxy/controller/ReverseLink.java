package com.virtualdrive.proxy.controller;
import android.os.Handler;
import android.os.Looper;
import java.io.*;
import java.net.*;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.TimeUnit;
final class ReverseLink {
    interface Listener {void ready();void response(String command,String payload);void failed(String why);}
    final byte[] key;final Listener listener;final Handler ui=new Handler(Looper.getMainLooper());
    final ArrayBlockingQueue<String> commands=new ArrayBlockingQueue<>(1);
    volatile boolean closed=false,authenticated=false;volatile Socket active;ServerSocket server;Thread worker;
    ReverseLink(String secret,Listener listener){this.key=AppWire.pairingSecret(secret);this.listener=listener;}
    boolean connect(){try{server=new ServerSocket();server.setReuseAddress(true);server.bind(new InetSocketAddress(AppWire.PORT),2);worker=new Thread(this::run,"vd-app-services");worker.setDaemon(true);worker.start();return true;}catch(IOException e){close();return false;}}
    void run(){try{
        while(!closed){
            try(Socket sock=server.accept()){
                active=sock;sock.setSoTimeout(4000);sock.setTcpNoDelay(true);
                InputStream in=new BufferedInputStream(sock.getInputStream());OutputStream out=new BufferedOutputStream(sock.getOutputStream());
                String ctx;
                try{ctx=AppWire.handshake(in,out,key);}catch(Exception bad){continue;} // unpaired clients cannot dispatch commands
                if(closed)return;authenticated=true;ui.post(()->{if(!closed)listener.ready();});long seq=1;
                while(!closed){String cmd=commands.poll(12,TimeUnit.SECONDS);if(cmd==null)throw new IOException("idle timeout");sock.setSoTimeout(cmd.equals("@cfg/save")?60000:cmd.startsWith("@cfg/")?15000:4000);String reply=AppWire.request(in,out,key,ctx,seq++,cmd);ui.post(()->{if(!closed)listener.response(cmd,reply);});}
            }finally{active=null;}
        }
    }catch(Exception e){if(!closed)ui.post(()->{if(!closed)listener.failed("Reverse channel lost. Reconnect; motor state unknown.");});}finally{authenticated=false;}}
    boolean send(String cmd){return !closed&&authenticated&&commands.offer(cmd);}
    void close(){closed=true;authenticated=false;commands.clear();try{if(active!=null)active.close();}catch(IOException ignored){}try{if(server!=null)server.close();}catch(IOException ignored){}if(worker!=null)worker.interrupt();}
}
