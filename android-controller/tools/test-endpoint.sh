#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
javac -d "$tmp" app/src/main/java/com/virtualdrive/proxy/controller/Endpoint.java tools/EndpointTest.java
java -cp "$tmp" com.virtualdrive.proxy.controller.EndpointTest
