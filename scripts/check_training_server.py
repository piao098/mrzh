"""Read-only status check for the MRZH model-training host."""
from server_expand import connect, run


def main():
    client = connect()
    try:
        print(run(client, "hostname; nvidia-smi --query-compute-apps=pid,process_name,used_gpu_memory --format=csv,noheader; df -h /root/shared-nvme; ls -ld /root/shared-nvme/training/.venv /root/shared-nvme/mrzh_expand_1000_20261209/runs/expand1000; ps -eo pid,etime,cmd | grep -E '[t]rain.py|[u]ltralytics' || true"))
    finally:
        client.close()


if __name__ == "__main__":
    main()
