package com.virtualdrive.proxy.controller;
import java.net.*;import java.io.*;import java.util.Arrays;
public class WireTest {
 public static void main(String[] a)throws Exception{
  byte[] k=new byte[32];Arrays.fill(k,(byte)11);
  if(!AppWire.mac(k,"Hi There").equals("198a607eb44bfbc69903a0f1cf2bbdc5ba0aa3f3d9ae3c1c7a3b1696a0b68cf7"))throw new AssertionError("HMAC");
  try(ServerSocket ss=new ServerSocket(24120);Socket s=ss.accept()){
   s.setSoTimeout(5000);InputStream in=new BufferedInputStream(s.getInputStream());OutputStream out=s.getOutputStream();String ctx=AppWire.handshake(in,out,k);long seq=1;
   String[] commands={"status","gain:22","hold-bench","arm-bench","stop"};
   String[] expected={"\"armed\": false","\"gain\": 22","\"bench_hold\": true","\"armed\": true","\"armed\": false"};
   for(int i=0;i<commands.length;i++){String r=AppWire.request(in,out,k,ctx,seq++,commands[i]);if(!r.contains(expected[i]))throw new AssertionError(r);}
   System.out.println("PASS Java HMAC + authenticated reverse handshake + five commands");
  }
 }
}
