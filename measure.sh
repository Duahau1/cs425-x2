#!/usr/bin/env bash
# X2 measure.sh - run every measurement for one vantage point.
# usage: ./measure.sh laptop|onyx|codespace

# ---- everything this script measures, in one place ----
HANDSHAKE_TARGETS=(
  "boise-state:www.boisestate.edu"
  "cdn:example.com"
  "utah:mirrors.xmission.com"
  "california:mirrors.ocf.berkeley.edu"
  "newyork:mirrors.rit.edu"
  "germany:ftp.fau.de"
  "japan:ftp.jaist.ac.jp"
)
BAD_TARGETS=(
  "expired:expired.badssl.com"
  "wrong-host:wrong.host.badssl.com"
  "self-signed:self-signed.badssl.com"
  "untrusted-root:untrusted-root.badssl.com"
  "revoked:revoked.badssl.com"
)
DOWNLOADS=(
  "utah:mirrors.xmission.com"
  "japan:ftp.jaist.ac.jp"
)
DOWNLOAD_PATH=/debian/dists/trixie/main/binary-amd64/Packages.gz
ROUTES=(mirrors.xmission.com ftp.jaist.ac.jp)
# --------------------------------------------------------

usage() { echo "usage: $0 laptop|onyx|codespace" >&2; exit 1; }
[ $# -eq 1 ] || usage
case "$1" in
  laptop|onyx|codespace) VANTAGE=$1 ;;
  *) usage ;;
esac

cd "$(dirname "$0")" || exit 1
OUT="measurements-$VANTAGE.txt"

marker() { printf '\n=== %s  %s ===\n' "$1" "$(date -u +%H:%M:%S)"; }
name_of() { echo "${1%%:*}"; }
host_of() { echo "${1#*:}"; }

# run a command if it exists, otherwise say so
try() {
  if command -v "$1" >/dev/null 2>&1; then "$@" 2>&1; else echo "($1 not available)"; fi
}

header() {
  echo "=== x2 measure.sh  vantage=$VANTAGE ==="
  echo "date      $(date -u +%Y-%m-%dT%H:%M:%SZ)"
  echo "hostname  $(hostname)"
  echo "uname     $(uname -a)"
  echo "commit    $(git rev-parse --short HEAD 2>&1)"
  echo "openssl   $(openssl version 2>&1)"
  if command -v brew >/dev/null 2>&1 && [ -x "$(brew --prefix openssl@3 2>/dev/null)/bin/openssl" ]; then
    echo "openssl@3 $("$(brew --prefix openssl@3)/bin/openssl" version) (the one tlscheck links against)"
  fi
  echo "curl      $(curl --version)"
  echo
  if command -v ip >/dev/null 2>&1; then
    echo "--- ip -4 addr ---"; ip -4 addr
    echo "--- ip route ---";   ip route
    echo "--- ip neigh ---";   ip neigh
  else
    echo "--- ip not available; ifconfig / netstat / arp instead ---"
    echo "--- ifconfig (inet lines) ---"; ifconfig | grep -E '^[a-z0-9]+:|inet '
    echo "--- default route (netstat -rn -f inet) ---"; netstat -rn -f inet | head -8
    echo "--- neighbor table (arp -an) ---"; arp -an
  fi
  if [ "$VANTAGE" = laptop ]; then
    echo
    echo "--- laptop link ---"
    if [ "$(uname)" = Darwin ]; then
      echo "(system_profiler SPAirPortDataType: 802.11 standard, channel, signal / noise, transmit rate)"
      system_profiler SPAirPortDataType 2>&1
      echo "--- en0 media (cable speed/duplex if wired) ---"
      ifconfig en0 2>&1 | grep -E 'media|status'
    else
      try iw dev
      try iwconfig
      try ethtool eth0
    fi
  fi
}

addr_of() { # first IPv4 address tlscheck resolves for a host
  ./tlscheck -4 "$1" 2>/dev/null | sed -n 's/.* -> \([0-9.]*\):[0-9]* (IPv4).*/\1/p' | head -1
}

ripe_network_info() { # print the answer, remember the AS numbers it names
  local out
  out=$(curl -sS --max-time 30 "https://stat.ripe.net/data/network-info/data.json?resource=$1" 2>&1)
  echo "$out"
  echo "$out" | tr -d '\n ' | grep -oE '"asns":\[[^]]*\]' | grep -oE '[0-9]+' >> "$ASFILE"
}

main() {
  make || { echo "build failed, not measuring" >&2; return 1; }
  header

  local failed=0 t name host rc ip
  ASFILE=$(mktemp)

  marker "public address"
  PUBLIC=$(curl -sS --max-time 30 https://checkip.amazonaws.com/ 2>&1)
  echo "$PUBLIC"

  addrs=("$PUBLIC")
  for t in "${HANDSHAKE_TARGETS[@]}"; do
    addrs+=("$(addr_of "$(host_of "$t")")")
  done
  for ip in "${addrs[@]}"; do
    [ -n "$ip" ] || continue
    marker "who owns $ip"
    ripe_network_info "$ip"
  done
  for asn in $(sort -un "$ASFILE"); do
    marker "AS$asn overview"
    curl -sS --max-time 30 "https://stat.ripe.net/data/as-overview/data.json?resource=AS$asn" 2>&1
    echo
  done
  rm -f "$ASFILE"

  for t in "${HANDSHAKE_TARGETS[@]}"; do
    name=$(name_of "$t"); host=$(host_of "$t")
    marker "handshake $name"
    ./tlscheck -4 -n 5 "$host"; rc=$?
    echo "exit status $rc"
    [ $rc -eq 0 ] || failed=$((failed + 1))
  done

  for t in "${BAD_TARGETS[@]}"; do
    name=$(name_of "$t"); host=$(host_of "$t")
    marker "bad certificate $name"
    ./tlscheck -4 "$host"; rc=$?
    if [ $rc -eq 1 ]; then
      echo "exit status 1, trying once more"
      ./tlscheck -4 "$host"; rc=$?
    fi
    echo "exit status $rc"
  done

  for t in "${DOWNLOADS[@]}"; do
    name=$(name_of "$t"); host=$(host_of "$t")
    for trial in 1 2; do
      marker "download $name (trial $trial)"
      curl -4 -sS --max-time 300 -o /dev/null \
        -w 'namelookup    %{time_namelookup}\nconnect       %{time_connect}\nappconnect    %{time_appconnect}\nstarttransfer %{time_starttransfer}\ntotal         %{time_total}\n4-tuple       %{local_ip}:%{local_port} -> %{remote_ip}:%{remote_port}\nhttp_code     %{http_code}\nsize_download %{size_download} bytes\nspeed         %{speed_download} bytes/s\n' \
        "https://$host$DOWNLOAD_PATH"; rc=$?
      echo "exit status $rc"
      [ $rc -eq 0 ] || failed=$((failed + 1))
    done
  done

  for host in "${ROUTES[@]}"; do
    marker "route $host"
    if command -v mtr >/dev/null 2>&1; then
      mtr -n -z -T -P 443 -r -c 3 "$host" 2>&1 || echo "note: mtr failed (it may need sudo); continuing"
    else
      echo "note: mtr is not installed here; continuing"
    fi
  done

  marker "neighbors"
  if command -v ip >/dev/null 2>&1; then ip neigh; else arp -an; fi

  printf '\n=== done in %s s, %s failed ===\n' "$SECONDS" "$failed"
}

main 2>&1 | tee "$OUT"
