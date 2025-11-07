
## STA steer policy configuration ##
````
config sta_steering
    option enable_sta_steer '1'
    option rcpi_threshold_2g '75'
    option rcpi_threshold_5g '85'
    option rcpi_threshold_6g '85'
    option report_rcpi_threshold_2g '85'
    option report_rcpi_threshold_5g '95'
    option report_rcpi_threshold_6g '95'
	:
    .
    option plugins_enabled '1'
    option plugins_policy 'any'     # 'any' or 'all'. default = 'any'
    list plugins 'rate'
    list plugins 'rcpi'
````

## Plugin 'rcpi' config options ##

````
config sta-steer 'rcpi'
    option enabled '1'
    option diffsnr '8'
    option bandsteer '0'
    option use_bcn_metrics '1'            # currently no effect. Always used.
    option use_usta_metrics '1'           # currently no effect. Always used.
    option steer_int '180'
    option steer_retry_int '30'           # deprecated. Not used anymore.
    option steer_disabled_int '30'        # deprecated. Not used anymore.
    :
    .
    option max_steer_attempt '-1'         # default = -1 (unlimited)
````

## Plugin 'rate' config options ##

````
config sta-steer 'rate'
    option enabled '1'
    option bandsteer '0'
    option threshold '40'
    option boost '20'
    option steer_int '180'
    :
    .
    option max_steer_attempt '1'         # max 1 attempt in STA's connection session
````
