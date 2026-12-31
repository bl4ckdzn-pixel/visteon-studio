#!/bin/sh
# udhcpc script. Touches only the bridge's network card and the name servers.
case $1 in
bound|renew)
    ifconfig "$interface" "$ip" netmask "${subnet:-255.255.255.0}"
    for r in $router; do
        route del default dev "$interface" 2>/dev/null
        route add default gw "$r" dev "$interface"
        break
    done
    : > /tmp/resolv.new
    for d in $dns; do echo "nameserver $d" >> /tmp/resolv.new; done
    cat /tmp/resolv.new > /etc/resolv.conf ;;
esac
