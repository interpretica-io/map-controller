#ifndef CNTLR_SON_H
#define CNTLR_SON_H

int cntlr_son_plugin_response_cb(void *cntlr, const char *json_response);

int cntlr_son_plugin_doit(void *cntlr, void *plugin_private,
			  int (*son_plugin_response_cb)(void *cntlr, const char *json_response));


#endif /* CNTLR_SON_H */
