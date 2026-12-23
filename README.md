# NOS-projekat1
Prvi projkat za predmet "Napredni operativni sistemi"

Projekat proširuje Linux kernel na dva načina, novim **sistemskim pozivima** i **kernel modulima** kojima se pristupa preko `ioctl`. Na oba načina su urađene iste dve funkcionalnosti:

1. **Hello World**: ispisuje poruku u kernel log.
2. **my_threads**: za zadati PID vraća podatke o svim nitima procesa (stanje, prioritet, raspoređivanje, afinitet, CPU vreme, promene konteksta).

**Okruženje:** Arch Linux (x86_64), zen kernel `7.3.6-zen1`.

## Struktura repozitorijuma

`kernel/hello_world.c` - Sistemski poziv `hello_world` (broj 473)
`kernel/my_threads.c` - Sistemski poziv `my_threads` (broj 474)
`kernel/hello_misc.c` - Modul, uređaj `/dev/hello_world_misc`
`kernel/my_threads_mod.c` - Modul, uređaj `/dev/my_threads`
`include/uapi/linux/my_threads.h` - Strukture i `ioctl` komanda, zajedničke za kernel i korisnički prostor
`test1.c` - Test sistemskog poziva `hello_world`
`test_ioctl.c` - Test modula `hello_misc`
`test_threads.c` - Prikaz niti procesa, preko sistemskog poziva ili modula
`multithread.c` - Višenitni program koji služi kao proces za posmatranje
`configs/config-7.3.6-zen-kernel` - Konfiguracija kernela
`build.log`, `kernelver.txt`, `syscall_num.txt` - Zapis kompajliranja, verzija kernela i broj poziva `hello_world`

Potrebni paketi:

```bash
sudo pacman -S --needed base-devel git bc cpio pahole perl python openssl libelf ncurses zstd
```

Izvorni kod kernela i projekat treba da budu jedan pored drugog:

```bash
mkdir -p ~/kernel && cd ~/kernel
git clone --depth 1 --branch v7.3.6-zen1 https://github.com/zen-kernel/zen-kernel.git
git clone https://github.com/NikolaDX/NOS-projekat1.git
```

Kopiranje fajlova projekta u stablo kernela:

```bash
cp NOS-projekat1/kernel/*.c zen-kernel/kernel/
cp NOS-projekat1/include/uapi/linux/my_threads.h zen-kernel/include/uapi/linux/
cp NOS-projekat1/configs/config-7.3.6-zen-kernel zen-kernel/.config
cd zen-kernel
```

## Dodavanje u tabelu sistemskih poziva

U fajl `arch/x86/entry/syscalls/syscall_64.tbl`, iza poslednjeg `common` poziva, a pre x32 poziva koji počinju od broja 512, dodati:

```text
473	common	hello_world		sys_hello_world
474	common	my_threads		sys_my_threads
```

## Izmena `kernel/Makefile`

Na kraj fajla `zen-kernel/kernel/Makefile` dodati:

```makefile
obj-y += hello_world.o my_threads.o
obj-m += hello_misc.o my_threads_mod.o
```

## Kompajliranje i instalacija kernela

```bash
make olddefconfig
make -j$(nproc)

KVER=$(make -s kernelrelease)
sudo make modules_install
sudo cp arch/x86/boot/bzImage /boot/vmlinuz-$KVER
sudo mkinitcpio -k $KVER -g /boot/initramfs-$KVER.img
```

Zatim dodati kernel u boot meni. Za GRUB:

```bash
sudo grub-mkconfig -o /boot/grub/grub.cfg
sudo reboot
```

Nakon pokretanja, `uname -r` treba da prikaže novi kernel.

## Kompajliranje C programa

```bash
cd ~/kernel/NOS-projekat1

gcc -Wall -o test1 test1.c
gcc -Wall -o test_ioctl test_ioctl.c
gcc -Wall -pthread -o multithread multithread.c
gcc -Wall -o test_threads test_threads.c
```
