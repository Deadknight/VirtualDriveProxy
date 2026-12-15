package com.virtualdrive.proxy.controller;

/** UI-thread only. Keep the wire single-flight; permit one explicit action behind a read-only poll. */
final class PollActionQueue {
    private String queued;
    boolean controlsReady(String inFlight) {
        return queued == null && (inFlight == null || "status".equals(inFlight));
    }
    boolean stopReady(String inFlight) {
        return (inFlight == null || "status".equals(inFlight)) && !"stop".equals(queued);
    }
    boolean offer(String inFlight, String action) {
        if (!"status".equals(inFlight) || action == null || "status".equals(action)) return false;
        if (queued != null && !"stop".equals(action)) return false;
        if ("stop".equals(queued)) return false;
        queued = action;
        return true;
    }
    String take() { String action=queued; queued=null; return action; }
    void clear() { queued=null; }
}
