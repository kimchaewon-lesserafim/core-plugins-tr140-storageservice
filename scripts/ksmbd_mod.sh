#!/bin/sh /etc/rc.common

start() {
    if ! lsmod | grep ksmbd > /dev/null
    then
            insmod /lib/modules/$(uname -r)/ksmbd.ko
    fi
}

stop() {
    killall ksmbd.mountd
    ksmbd.control -s
    echo hard > /sys/class/ksmbd-control/kill_server
}

restart() {
    stop
    start
}

