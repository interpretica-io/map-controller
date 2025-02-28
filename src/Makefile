EXECS = mapcontroller
CFLAGS+=-I. -Iutils -D_GNU_SOURCE
#CFLAGS+= -g -Wall -Werror
CFLAGS+= -g -Wall

ifeq (,$(findstring EASYMESH_VERSION,$(CFLAGS)))
$(info 'EASYMESH_VERSION is not set. Build for 6')
CFLAGS+=-DEASYMESH_VERSION=6
endif

OBJS = \
	timer.o \
	utils/debug.o \
	utils/liblist.o \
	utils/utils.o \
	wifi_opclass.o \
	sta.o \
	mactable.o \
	topology.o \
	cntlr_commands.o \
	cntlr_commands_impl.o \
	cntlr_ubus.o \
	cntlr.o \
	cntlr_map.o \
	cntlr_tlv.o \
	cntlr_cmdu.o \
	acs.o \
	qos.o \
	config.o \
	main.o \
	dpp.o \
	scan.o \
	steer.o

OBJS += steer_module.o

LIBS = -lubus -lubox -ljson-c -lblobmsg_json -luci -pthread
LIBS += -rdynamic -ldl
LIBS += -leasy -lwifiutils
LIBS += -lieee1905 -lmaputil
ifneq (,$(findstring USE_LIBDPP,$(CFLAGS)))
LIBS += -ldpp
endif

plugin_subdirs ?= $(wildcard plugins/*/*)
plugin_sofile = $(wildcard $(d)/*.so)
plugin_files = $(foreach d, $(plugin_subdirs), $(plugin_sofile))
HOOKS = pre-commit

.PHONY: all check clean plugins FORCE

all: $(EXECS) plugins

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

mapcontroller: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

plugins:
	@echo "$(plugin_subdirs)"
	for i in $(plugin_subdirs); do [ -d $$i ] && CFLAGS="$(CFLAGS)" $(MAKE) -C $$i all; done

install-hooks:
	$(foreach hook, $(HOOKS), ln -s -f ../../hooks/$(hook) ../.git/hooks/$(hook);)

check: FORCE
	@cppcheck --quiet --enable=all --inconclusive --std=c99 \
		--suppress=variableScope \
		--suppress=unusedVariable \
		--suppress=unreadVariable \
		--suppress=funcArgNamesDifferent \
		--suppress=unusedFunction \
		--suppress=wrongPrintfScanfArgNum \
		--suppress=redundantAssignment \
		-I. -Iutils \
		. 2> cppcheck.out

test: CFLAGS += -fPIC
test: ${OBJS}
	${CC} ${LDFLAGS} -shared -o libmapcontroller.so ${OBJS} ${LIBS}

unit-test: coverage
	make -C ../test/cmocka unit-test MAPCNTLR_LIB_DIR=$(PWD)

coverage: CFLAGS  += -g -O0 -fprofile-arcs -ftest-coverage -fPIC
coverage: LDFLAGS += --coverage
coverage: test mapcontroller
	$(foreach testprog, $(CODECOVERAGE_SRC), $(GCOV) $(testprog);)


clean:
	rm -f *.o *.so utils/*.o utils/*.so $(EXECS)
	for i in $(plugin_subdirs); do [ -d $$i ] && $(MAKE) -C $$i clean; done

FORCE:
