package com.virtualdrive.proxy.controller;
class EndpointTest {public static void main(String[] args){
  String[][] good={{"192.168.1.1","ws://192.168.1.1/ws"},{"http://10.0.2.2:8765/","ws://10.0.2.2:8765/ws"},{"ws://127.0.0.1:8765/ws","ws://127.0.0.1:8765/ws"},{"https://example.test","wss://example.test/ws"}};
  for(String[] c:good)if(!Endpoint.normalize(c[0]).equals(c[1]))throw new AssertionError(c[0]);
  String[] bad={"ws://8.8.8.8/ws","ws://foo.local/ws","http://192.168.0.1/foo","http://192.168.0.1/?q=x","http://user@192.168.0.1","ws://192.168.001.1","ws://10.0.2.2:0","ws://10.0.2.2:65536","ftp://10.0.2.2","ws://192.168.1.1/#x"};
  for(String c:bad){try{Endpoint.normalize(c);throw new AssertionError(c);}catch(IllegalArgumentException expected){}}
  System.out.println("PASS: endpoint normalization and private cleartext restrictions (14 cases)");
}}
