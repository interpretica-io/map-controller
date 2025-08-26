
#include "cntlr.h"

int cntlr_son_plugin_response_cb(void *cntlr, const char *json)
{
	struct controller *c = (struct controller *)cntlr;

	// TODO: parse received topology json
	// and issue bsta steer to the appropriate agents.
	
	UNUSED(c);
	cntlr_err(LOG_SON, "%s: ------------>\n", __func__);

	return 0;
}

int cntlr_son_plugin_doit(void *cntlr, void *plugin_private,
			  int (*son_plugin_response_cb)(void *cntlr, void *json_response))
{
	cntlr_err(LOG_SON, "%s: ------------>\n", __func__);

	return 0;
}
