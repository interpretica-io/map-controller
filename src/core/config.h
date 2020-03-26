/*
 * config.h - controller configurations
 *
 * Copyright (C) 2019 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 */

#ifndef CONFIG_H
#define CONFIG_H

/* TODO: placeholder for now */

struct controller_config {
	bool enabled;
};

struct config {
	struct controller_config cntlr;
};

#endif
