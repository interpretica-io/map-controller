
#include "cntlr.h"
#include "cntlr_apis.h"

#include "timer.h"
#include "timer_impl.h"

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
	struct controller *c = (struct controller *)cntlr;
	char *jstr = cntlr_get_topology(cntlr);

	if (!jstr) {
		if (errno == EAGAIN) {
			timer_set(&c->son_timer, 2000);
			return 0;
		}

		return -1;
	}

	cntlr_err(LOG_SON, "%s", jstr);
	free(jstr);

	return 0;
}
