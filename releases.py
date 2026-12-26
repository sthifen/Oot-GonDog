#!/usr/bin/env python3
# Rehace releases.json (la copia que lee GonDog si GitHub da 403). Correr y subir tras CADA cambio en los releases.
import json, subprocess
r = json.loads(subprocess.check_output(["gh", "api", "repos/sthifen/Oot-GonDog/releases?per_page=30"]))
A = ("name", "size", "digest", "updated_at", "browser_download_url")
out = [{**{k: x[k] for k in ("tag_name", "name", "published_at", "body", "draft", "prerelease")},
        "assets": [{k: a[k] for k in A} for a in x["assets"]]} for x in r if not x["draft"]]
open(__file__.rsplit("/", 1)[0] + "/releases.json" if "/" in __file__ else "releases.json", "w").write(json.dumps(out, ensure_ascii=False, indent=1) + "\n")
print(len(out), "versiones")
