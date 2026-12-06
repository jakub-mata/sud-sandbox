all:
	$(MAKE) -C heimdall
	$(MAKE) -C asgard

clean:
	$(MAKE) -C heimdall clean
	$(MAKE) -C asgard clean

.PHONY: clean
