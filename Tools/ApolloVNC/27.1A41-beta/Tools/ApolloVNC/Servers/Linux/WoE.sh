#!/bin/bash

# WoE = WiFi-over-Ethernet
#
# Script bundled with ApolloVNCServer 
# Allows Vampire cards to be connected
# directly to the Linux ethernet and
# acces internet via the WiFi

# check if argument is given
if [ -z "$1" ]; then
    echo "Usage: $0 {install|start}"
    exit 1
fi

case "$1" in
    install)
        	echo "Configure and install WiFi-over-Ethernet (WoE) ..."
        	echo "Autodetecting interfaces and setting up default values ..."
        	ETH_IF=$(ip -o link show | awk -F': ' '/link\/ether/ {print $2}' | grep -v wlan | head -n1)
			WIFI_IF=$(for i in /sys/class/net/*; do
  			iface=$(basename "$i")
  			if [[ -d "$i/wireless" ]]; then
    			echo "$iface"
  			fi
			done | head -n1)
			
			ETH_IP="192.168.2.1"
			DHCP_LO="50"
			DHCP_HI="150"
			DNS1="8.8.8.8"
			DNS2="8.8.4.4"
			
			while true; do
    			
    			echo "Current settings:"
				echo "a) Ethernet: $ETH_IF"
				echo "b) WiFi: $WIFI_IF"
				echo "c) Gateway (IP): $ETH_IP"
				echo "d) DHCP range - low: $DHCP_LO"
				echo "e) DHCP range - high: $DHCP_HI"
				echo "f) DNS1 domain name server: $DNS1"
				echo "g) DNS2 domain name server: $DNS2"
			
				echo "Press Enter to continue or choose (a .. b) to change. "
				read -r -p "(q) to exit the script: " choice
			
    			case "$choice" in
        			"")
            			# user pressed Enter → accept values
            			break
            		;;
        			a)
            			read -p "Enter new ethernet interface: " ETH_IF
            		;;
        			b)
            			read -p "Enter new wireless interfaces: " WIFI_IF
            			;;
            		c)
            			read -p "Enter new gateway (static ip): " ETH_IP
            		;;
            		d)
            			read -p "DHCP range - low value: " DHCP_LO
            		;;
            		e)
            			read -p "DHCP range - high value: " DHCP_HI
            		;;
            		f)
            			read -p "Domain name server (1): " DNS1
            		;;
            		g)
            			read -p "Domain name server (2): " DNS2
            		;;
        			*)
            			echo "Exit"
            			exit 1
            			;;
   				esac
    			
    			echo
    			
			done	
			
			ETH_IP_PRE="${ETH_IP%.*}"
			
        	echo "Install iptables dnsmasq ..."
        	sudo apt-get install iptables dnsmasq
        	
        	echo "Configure dnsmasq.conf ..."
        	
        	DNS_CONF="/etc/dnsmasq.conf"
			BLOCK_START="# --- WoE CONFIG START ---"
			BLOCK_END="# --- WoE CONFIG END ---"

			# derive values
			GW_IP="$ETH_IP"
		
			# remove previous block (prevents duplicates)
			sudo sed -i "/$BLOCK_START/,/$BLOCK_END/d" "$DNS_CONF"

			# append fresh config block
			sudo tee -a "$DNS_CONF" > /dev/null <<EOF

$BLOCK_START
interface=$ETH_IF
dhcp-range=$ETH_IP_PRE.$DHCP_LO,$ETH_IP_PRE.$DHCP_HI,12h
dhcp-option=3,$GW_IP   # gateway
dhcp-option=6,$DNS1,$DNS2 # DNS
$BLOCK_END
EOF

			echo "Create bringup script ..."

			OUT="/usr/local/sbin/WoE_run"

			sudo tee "$OUT" > /dev/null <<EOF
#!/bin/bash

# enable IP forwarding
sudo sysctl -w net.ipv4.ip_forward=1

# configure LAN interface
sudo ip addr flush dev $ETH_IF
sudo ip addr add $ETH_IP/24 dev $ETH_IF
sudo ip link set $ETH_IF up

# restart dnsmasq
sudo systemctl restart dnsmasq

# NAT
sudo iptables -t nat -A POSTROUTING -o $WIFI_IF -j MASQUERADE

# forwarding
sudo iptables -A FORWARD -i $ETH_IF -o $WIFI_IF -j ACCEPT
sudo iptables -A FORWARD -i $WIFI_IF -o $ETH_IF -m conntrack --ctstate RELATED,ESTABLISHED -j ACCEPT
EOF

			sudo chmod +x "$OUT"  	
			
			# Fix for Ubuntu
			fullosstr=$(cat /etc/issue)
			distribution=${fullosstr%% *}
			# echo "$distribution"
			if [[ "$distribution" == "Ubuntu" ]]
			then
				echo "Applying fix for Ubuntu ..."
				echo "Disable systemd-resolved ..."
				sudo systemctl disable --now systemd-resolved
				echo "Replace it with dnsmasq ..."
				sudo rm -f /etc/resolv.conf
				echo "nameserver 8.8.8.8" | sudo tee /etc/resolv.conf
			else
				echo "No additional configurations for Debian."
			fi
        ;;
    start)
        echo "Starting WoE ..."
     	/usr/local/sbin/WoE_run
        ;;
    *)
        echo "Usage: $0 {install|start}"
        exit 1
        ;;
esac
