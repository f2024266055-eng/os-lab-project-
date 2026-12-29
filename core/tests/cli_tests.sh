#!/bin/sh
# CLI tests: exit codes, stdin/file input, output shape, robustness.
# Usage: MEMLAB_BIN=./build/memlab sh tests/cli_tests.sh
BIN=${MEMLAB_BIN:-./build/memlab}
EX=examples
pass=0
fail=0

check() {   # check <name> <condition-exit-status>
    if [ "$2" -eq 0 ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "FAIL: $1"; fi
}

# 1. every example runs, exits 0, prints exactly one line of JSON with ok:true
for f in $EX/*.json; do
    out=$($BIN "$f"); rc=$?
    [ $rc -eq 0 ]; check "$f exit 0" $?
    [ "$(printf '%s\n' "$out" | wc -l)" -eq 1 ]; check "$f single line" $?
    printf '%s' "$out" | python3 -c 'import sys,json; d=json.load(sys.stdin); assert d["ok"] is True'; check "$f valid json ok:true" $?
done

# 2. stdin and file input give identical output
a=$($BIN < $EX/replace_clock.json); b=$($BIN $EX/replace_clock.json)
[ "$a" = "$b" ]; check "stdin == file" $?

# 3. deterministic: two runs, same bytes
a=$($BIN $EX/replace_clock.json); b=$($BIN $EX/replace_clock.json)
[ "$a" = "$b" ]; check "deterministic" $?

# 4. invalid request: exit 1, error JSON on stdout, nothing on stderr
out=$(printf '{"op":"replace","algorithm":"fifo","frames":0,"reference":[1]}' | $BIN 2>/tmp/memlab_err.$$); rc=$?
[ $rc -eq 1 ]; check "invalid request exit 1" $?
printf '%s' "$out" | python3 -c 'import sys,json; d=json.load(sys.stdin); assert d["ok"] is False and d["error"]["code"]=="invalid_field"'; check "error json" $?
[ ! -s /tmp/memlab_err.$$ ]; check "nothing on stderr" $?
rm -f /tmp/memlab_err.$$

# 5. malformed / empty input
printf '' | $BIN >/dev/null; [ $? -eq 1 ]; check "empty stdin exit 1" $?
printf '{"op":' | $BIN >/dev/null; [ $? -eq 1 ]; check "truncated json exit 1" $?
printf '{"op":"alloc"}\000' | $BIN >/dev/null; [ $? -eq 1 ]; check "NUL byte exit 1" $?

# 6. missing file and bad usage: exit 2, JSON error
out=$($BIN /nonexistent/file.json); rc=$?
[ $rc -eq 2 ]; check "missing file exit 2" $?
printf '%s' "$out" | python3 -c 'import sys,json; d=json.load(sys.stdin); assert d["ok"] is False'; check "missing file json" $?
$BIN a b >/dev/null; [ $? -eq 2 ]; check "too many args exit 2" $?

# 7. input larger than the 1 MiB limit is refused without crashing
python3 -c 'import sys; sys.stdout.write("{\"op\":\"replace\",\"pad\":\"" + "x"*1100000 + "\"}")' | $BIN >/tmp/memlab_big.$$; rc=$?
[ $rc -eq 1 ]; check "oversized input exit 1" $?
grep -q input_too_large /tmp/memlab_big.$$; check "oversized input code" $?
rm -f /tmp/memlab_big.$$

# 8. random byte garbage never crashes (exit status 1, never a signal)
i=0
while [ $i -lt 30 ]; do
    head -c 300 /dev/urandom | $BIN >/dev/null 2>&1; rc=$?
    [ $rc -eq 1 ]; check "random garbage #$i exit 1 (got $rc)" $?
    i=$((i + 1))
done

echo "cli tests: $pass passed, $fail failed"
[ $fail -eq 0 ]
