#!/bin/bash
# Próba dodatku w Dockerze, z takimi adresami jak w Home Assistancie:  bash test_dodatku.sh
set -eu
cd "$(dirname "$0")"
D=$(mktemp -d)
sprzataj() { docker rm -f bociek-proba >/dev/null 2>&1 || true; docker network rm bociek-ha >/dev/null 2>&1 || true; }
trap sprzataj EXIT; sprzataj
docker build -q --build-arg BUILD_VERSION=proba -t bociek-portal .
docker network create --subnet 172.30.32.0/23 --gateway 172.30.32.1 bociek-ha >/dev/null
echo '{"dostep_z_sieci": false}' > "$D/options.json"
docker run -d --name bociek-proba --network host -v "$D:/data" bociek-portal >/dev/null
z() { docker run --rm --network bociek-ha --ip "$1" busybox wget -qO- -T 5 "http://172.30.32.1:45080$2" 2>&1 || true; }
for _ in $(seq 20); do z 172.30.32.2 / | grep -q "<title>Bociek Portal" && break; sleep 1; done
z 172.30.32.2 / | grep -q "<title>Bociek Portal"
z 172.30.32.2 /api/moduly | tee /dev/stderr | grep -q '"moze_zmieniac": true.*' ; echo
z 172.30.32.2 /api/moduly | grep -q '"siec_blad": null'
z 172.30.32.9 /api/moduly | grep -q 403            # inny dodatek nie wejdzie
! curl -s --noproxy '*' -m 3 http://127.0.0.1:45080/ >/dev/null   # z sieci domowej też nie
docker stop -t 8 bociek-proba >/dev/null
[ "$(docker inspect -f '{{.State.ExitCode}}' bociek-proba)" = 0 ]
docker logs bociek-proba
echo "Dodatek: OK"
