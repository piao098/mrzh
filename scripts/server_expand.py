"""Stage, run, and retrieve the MRZH video expansion on model-training."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile

import paramiko


ROOT = Path(__file__).resolve().parents[1]
NOTE = Path(r"G:\code base\ssh_key\server-notes\model-training\README.md")
REMOTE = "/root/shared-nvme/mrzh_expand_1000_20261209"
PACKAGE = ROOT / "runs/server_pack_1000_20261209_v4.zip"
HOST = "ssh.zw1.paratera.com"
PORT = 2222
USER = "root@ackcs-00gjibyd"


def connect():
    password = next(line.split(":", 1)[1].strip()
                    for line in NOTE.read_text(encoding="utf-8").splitlines()
                    if line.lower().startswith("- password:"))
    client = paramiko.SSHClient()
    client.load_host_keys(str(Path.home() / ".ssh/known_hosts"))
    client.set_missing_host_key_policy(paramiko.RejectPolicy())
    client.connect(HOST, port=PORT, username=USER, password=password,
                   look_for_keys=False, allow_agent=False, timeout=20,
                   banner_timeout=20, auth_timeout=20)
    return client


def run(client, command, timeout=60):
    _, stdout, stderr = client.exec_command(command, timeout=timeout)
    out = stdout.read().decode("utf-8", errors="replace")
    err = stderr.read().decode("utf-8", errors="replace")
    code = stdout.channel.recv_exit_status()
    if code:
        raise RuntimeError(f"command failed ({code}): {command}\n{out}\n{err}")
    return out.strip()


def remote_hash(client, path):
    return run(client, f"sha256sum '{path}' | cut -d ' ' -f 1")


def local_hash(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(4 * 1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def stage(client):
    manifest = json.loads(__import__("zipfile").ZipFile(PACKAGE).read("manifest.json"))
    print(run(client, f"mkdir -p '{REMOTE}/videos' '{REMOTE}/runs' '{REMOTE}/wheels' && df -h '{REMOTE}'"), flush=True)
    sftp = client.open_sftp()
    items = [(PACKAGE, REMOTE + "/" + PACKAGE.name)]
    items += [(Path(video["local"]), REMOTE + "/" + video["server"])
              for video in manifest["videos"]]
    items += [(wheel, REMOTE + "/wheels/" + wheel.name)
              for wheel in sorted((ROOT / "runs/server_wheels").glob("*.whl"))]
    for local, remote in items:
        expected = local_hash(local)
        try:
            size = sftp.stat(remote).st_size
            if size == local.stat().st_size and remote_hash(client, remote) == expected:
                print("already staged",local.name,local.stat().st_size,flush=True)
                continue
        except FileNotFoundError:
            pass
        print("uploading",local.name,local.stat().st_size,flush=True)
        temporary = remote + ".part"
        sftp.put(str(local), temporary, confirm=True)
        if remote_hash(client, temporary) != expected:
            raise RuntimeError("上传校验失败: " + local.name)
        sftp.rename(temporary, remote)
        print("uploaded",local.name,flush=True)
    sftp.close()
    print(run(client, f"cd '{REMOTE}' && unzip -oq '{PACKAGE.name}' && "
              "python3 -c 'import json, pathlib; m=json.load(open(\"manifest.json\")); "
              "[print(v[\"server\"],pathlib.Path(v[\"server\"]).stat().st_size) for v in m[\"videos\"]]'",timeout=600),flush=True)


def setup(client):
    print(run(client, f"cd '{REMOTE}' && python3 -m venv --system-site-packages .venv && "
              "./.venv/bin/python -m pip install -q --no-deps wheels/*.whl && "
              "./.venv/bin/python -m pip install -q --index-url https://pypi.org/simple "
              "coloredlogs flatbuffers",timeout=180),flush=True)
    print(run(client, f"cd '{REMOTE}' && ./.venv/bin/python -c "
              "'import cv2,onnxruntime,numpy; print(cv2.__version__, "
              "hasattr(cv2,\"TrackerCSRT_create\"), "
              "onnxruntime.get_available_providers())'"),flush=True)


def status(client):
    print(run(client,f"cd '{REMOTE}' && "
              "(cat runs/expand1000/progress.json 2>/dev/null || true) && "
              "(tail -n 5 run.log 2>/dev/null || true) && "
              "(ps -eo pid,stat,etime,cmd | grep -E 'local_track.py|run.sh' | grep -v grep || true)"),flush=True)


def fetch(client, destination):
    if destination.exists():
        raise FileExistsError(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)
    archive = destination.with_suffix(".zip")
    if archive.exists():
        raise FileExistsError(archive)
    remote = REMOTE + "/review1000.zip"
    expected = remote_hash(client, remote)
    sftp = client.open_sftp()
    temporary = archive.with_suffix(".zip.part")
    sftp.get(remote, str(temporary))
    sftp.close()
    if local_hash(temporary) != expected:
        raise RuntimeError("下载哈希校验失败")
    temporary.rename(archive)
    with ZipFile(archive) as packed:
        if packed.testzip() is not None:
            raise RuntimeError("ZIP 完整性校验失败")
        prefix = destination.name + "/"
        if not all(name.startswith(prefix) and ".." not in Path(name).parts
                   for name in packed.namelist()):
            raise RuntimeError("压缩包路径不符")
        packed.extractall(destination.parent)
    print("review package retrieved", destination, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("stage", "setup", "status", "fetch"))
    parser.add_argument("--destination", type=Path)
    args = parser.parse_args()
    client = connect()
    try:
        if args.action == "stage":
            stage(client)
        elif args.action == "setup":
            setup(client)
        elif args.action == "status":
            status(client)
        elif args.action == "fetch":
            if args.destination is None:
                parser.error("fetch 需要 --destination")
            fetch(client, args.destination)
    finally:
        client.close()


if __name__ == "__main__":
    main()
