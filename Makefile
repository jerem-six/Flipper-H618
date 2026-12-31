flipper.so: flipper.c carry-v2.S objects.S objects.h
	gcc -O3 -mcpu=cortex-a53 -shared -fPIC -Wl,-z,now flipper.c -ldl -lcrypto -o $@
.PHONY: check
check: flipper.so
	gcc -O2 -fno-strict-aliasing -ffp-contract=off chain-test.c carry-test.S -lm -o chain-test
	./chain-test
	gcc -O3 -mcpu=cortex-a53 objects-test.c -lm -o objects-test
	./objects-test
