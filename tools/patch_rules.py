# -*- coding: latin-1 -*-
import os, sys

path = sys.argv[1] if len(sys.argv) > 1 else r"D:\Game\RA2\YRMOD\rulesmd.ini"

with open(path, "rb") as f:
    data = f.read()

old = b"DeploysInto=GACNST\r\n"
print("GACNST count:", data.count(old))

if b"MCVDeployWeapon" in data:
    print("already patched, abort")
    sys.exit(0)

assert data.count(old) == 1, "unexpected GACNST count"

data = data.replace(old, old + b"Primary=MCVDeployWeapon\r\n", 1)

new_block = (
    b"\r\n; ---- CtrlDeploy: weapon-triggered DeploysInto ----\r\n"
    b"[MCVDeployWeapon]\r\n"
    b"DeployWeapon=yes\r\n"
    b"Damage=0\r\n"
    b"Range=0.5\r\n"
    b"ROF=100\r\n"
    b"Projectile=Invisible\r\n"
    b"Speed=100\r\n"
    b"Warhead=MCVDeployWH\r\n"
    b"Report=\r\n"
    b"Anim=\r\n"
    b"\r\n"
    b"[MCVDeployWH]\r\n"
    b"CellSpread=0.1\r\n"
    b"PercentAtMax=1\r\n"
    b"Verses=0%,0%,0%,0%,0%,0%,0%,0%,0%,0%,0%\r\n"
)

if not data.endswith(b"\r\n"):
    data += b"\r\n"
data += new_block

with open(path, "wb") as f:
    f.write(data)

print("patched, new size:", len(data))
