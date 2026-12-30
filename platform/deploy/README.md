# Deployment

VM names and links come from `env` in the private folder. Everything here runs from the laptop, the work happens on VMs.

## Private network between VMs

WireGuard, interface `cpuw0`, one fixed address per name in `10.88.0.0/16`. The builder VM is the hub: it gives out addresses and keys. Pictures go directly from VM to VM, never through the hub.

```sh
net/net join VM NAME      # let a VM in, about 5 s, 25 s when it has to install WireGuard first. Prints its address
net/net list              # everyone, and round-trip times in ms
net/net near 8 front-a    # the 8 members closest together around front-a, one address per line
net/net speed A B         # gigabits per second from A to B
net/net remove NAME
```

- New members know everyone within 3 seconds. Distances are measured every 25 seconds.
- Programs listen on their `10.88.` address only, never on `0.0.0.0` or `::`.
- VMs made by one `boat new --count N` usually land in the same data centre. Check with `near`.
