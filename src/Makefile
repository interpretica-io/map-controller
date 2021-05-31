EXECS = mapcontroller
CFLAGS+=-I. -Iinclude -Iutils -Icore -Iipc -D_GNU_SOURCE
CFLAGS+= -g -Wall

OBJS = \
	utils/debug.o \
	utils/liblist.o \
	utils/utils.o \
	utils/alloctrace.o


IPC_OBJS = \
	ipc/comm.o \
	ipc/worker.o \
	ipc/msgqueue.o \
	ipc/comm_ubus.o

CNTLR_OBJS = \
	core/allsta.o \
	core/cntlr_ubus.o \
	core/cntlr.o \
	core/cntlr_map.o \
	core/cntlr_tlv_generator.o \
	core/cntlr_cmdu_generator.o \
	core/cntlr_map_debug.o \
	core/config.o \
	core/main.o

LIBS = -lubus -lubox -ljson-c -lblobmsg_json -luci -pthread
LIBS += -rdynamic -ldl
LIBS += -leasy
LIBS += -lieee1905 -lmaputil

plugin_subdirs ?= $(wildcard plugins/*)
plugin_sofile = $(wildcard $(d)/*.so)
plugin_files = $(foreach d, $(plugin_subdirs), $(plugin_sofile))
HOOKS = pre-commit

.PHONY: all check clean plugins FORCE

all: $(EXECS) plugins


%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

mapcontroller: $(OBJS) $(IPC_OBJS) $(CNTLR_OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

plugins:
	@echo "$(plugin_subdirs)"
	for i in $(plugin_subdirs); do [ -d $$i ] && $(MAKE) -C $$i all; done

install-hooks:
	$(foreach hook, $(HOOKS), ln -s -f ../../hooks/$(hook) ../.git/hooks/$(hook);)

check: FORCE
	@cppcheck --quiet --enable=all --inconclusive --std=c99 \
		--suppress=variableScope \
		--suppress=unusedVariable \
		--suppress=unreadVariable \
		--suppress=funcArgNamesDifferent \
		--suppress=unusedFunction \
		-I. -Iutils -Icore -Iipc -Iinclude \
		. 2> cppcheck.out

test: CFLAGS += -fPIC
test: ${OBJS} $(IPC_OBJS) $(CNTLR_OBJS)
	${CC} ${LDFLAGS} -shared -o libmapcontroller.so ${OBJS} $(IPC_OBJS) $(CNTLR_OBJS) ${LIBS}

unit-test: coverage
	make -C ../test/cmocka unit-test MAPCNTLR_LIB_DIR=$(PWD)

coverage: CFLAGS  += -g -O0 -fprofile-arcs -ftest-coverage -fPIC
coverage: LDFLAGS += --coverage
coverage: test mapcontroller
	$(foreach testprog, $(CODECOVERAGE_SRC), $(GCOV) $(testprog);)


clean:
	rm -f *.o *.so utils/*.o utils/*.so ipc/*.o core/*.o $(EXECS)
	for i in $(plugin_subdirs); do [ -d $$i ] && $(MAKE) -C $$i clean; done

FORCE:
