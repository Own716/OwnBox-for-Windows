"""Create a disposable desktop database using SQL from v1.0.2."""
import pathlib
import re
import sqlite3
import subprocess
import sys

target = pathlib.Path(sys.argv[1])
if target.exists():
    raise FileExistsError(target)
with sqlite3.connect(target) as db:
    for repository in ("Groups", "Profiles", "Routes", "Settings"):
        source = subprocess.check_output(
            ["git", "show", f"v1.0.2:src/database/{repository}Repo.cpp"],
            cwd=pathlib.Path(__file__).resolve().parents[2], text=True, encoding="utf-8")
        for statement in re.findall(r'CREATE TABLE IF NOT EXISTS \w+ \(.*?\n\s*\)(?=\s*\)")', source, re.S):
            db.execute(statement)
        for table, column, spec in re.findall(r'ALTER TABLE (\w+) ADD COLUMN (\w+) ([^"]+)"', source):
            if column not in [r[1] for r in db.execute(f"PRAGMA table_info({table})")]:
                db.execute(f"ALTER TABLE {table} ADD COLUMN {column} {spec}")
    db.executescript("""
        INSERT INTO groups(id,name,url,profiles_json) VALUES
          (71,'原有订阅','https://example.invalid/original','[701]'),(72,'保留分组','','[]');
        INSERT INTO groups_order VALUES (71,1),(72,0);
        INSERT INTO profiles(id,type,name,gid,latency,traffic_dl,outbound_json)
          VALUES (701,'socks','原有节点',71,132,1048576,'{"server":"192.0.2.1","server_port":1080,"type":"socks"}');
        INSERT INTO route_profiles(id,name) VALUES (81,'已有方案');
        INSERT INTO route_rules(route_profile_id,rule_order,name,domain_json,outbound_id)
          VALUES (81,0,'原有规则','["example.invalid"]',701);
        INSERT INTO settings(key,value) VALUES ('current_group','71');
    """)
    assert db.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
    assert not db.execute("PRAGMA foreign_key_check").fetchall()
