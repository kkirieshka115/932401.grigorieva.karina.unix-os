obj-m += tsulab.o

KBUILD_MODPOST_WARN := 1

all:
	make -C /home/akkira/wsl-kernel M=$(PWD) modules

clean:
	make -C /home/akkira/wsl-kernel M=$(PWD) clean
