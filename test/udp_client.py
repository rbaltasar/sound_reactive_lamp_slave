"""Send a raw UDP message to the lamps.

Usage: python3 udp_client.py MESSAGE NUM_LOOPS [TARGET_IP]

MESSAGE contains the bytes in hexadecimal format (see the UDP protocol in README.md).
Example, set all the lamps to red with an amplitude of 50%:

    python3 udp_client.py "04 ff ff 00 00 32" 100
"""
import socket
import sys
from time import sleep

UDP_IP = "239.1.2.3"  # Multicast group of the lamps
UDP_PORT = 7001


if __name__ == "__main__":

    if len(sys.argv) < 3:
        sys.exit(__doc__)

    message = bytes.fromhex(sys.argv[1])
    num_loops = int(sys.argv[2])
    target_ip = sys.argv[3] if len(sys.argv) > 3 else UDP_IP

    print("UDP target IP:", target_ip)
    print("UDP target port:", UDP_PORT)
    print("message:", message.hex(" "))

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    for i in range(num_loops):
        sock.sendto(message, (target_ip, UDP_PORT))
        sleep(0.01)
