<tbody>
  <tr>
    <td colspan="2">
      <div style="font-weight: bold">mapcontroller</div>
      <table style="width:100%">
        <tbody>
          <tr>
            <td>
              <div style="font-weight: bold; font-size: 14px">section</div>
            </td>
            <td>
              <div style="font-weight: bold; font-size: 14px">description</div>
            </td>
            <td>
              <div style="font-weight: bold; font-size: 14px">multi</div>
            </td>
            <td>
              <div style="font-weight: bold; font-size: 14px">required</div>
            </td>
            <td>
              <div style="font-weight: bold; font-size: 14px">options</div>
            </td>
          </tr>
          <tr>
            <td class="td_row_even">
              <div class="td_row_even">controller</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">Mapcontroller daemon Configuration</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">false</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">yes</div>
            </td>
            <td class="td_row_even">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">enabled</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">true</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enables mapcontroller daemon</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">network_id</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">auto</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Multi-AP network UUID</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">registrar</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">The bands on which mapcontroller acts as registrar, space separated</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">debug</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Mapcontroller debug level</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">log_feature</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">list</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">all</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">List of logging features to enable. Possible values: timer, steer, bsteer, apconfig, sta, dpp, dyncntlr, ts, qos, misc, channel, son, default, none, all</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">resend_num</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Number of retry attempts for CMDUs which expect a response if none is received</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">bcn_metrics_max_num</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">10</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Number of beacon metrics stored (per client).</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">stale_sta_timeout</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">30d</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Interval at which the disassociated stations are removed. Value can be specified using suffix for seconds/minutes/hours/days. For eg. 60s/10m/2h/1d. If no suffix is provided, the value is treated as seconds. Defaults to 30days for invalid or missing input</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">primary_vid</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Primary VID used for VLAN segregation. Today only 0 (vlan not supported) and 1 are supported.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">default_pcp</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Default PCP value</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">enable_ts</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enable traffic separation in the EasyMesh network.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">profile</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">passed EASYMESH_VERSION CFLAG</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">EasyMesh profile reported and used by map-controller.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">max_node_bh_hops</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Limit the max number of Wi-Fi backhaul links that are allowed in daisy-chained topology</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">plugin</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">list</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">List of controller plugins to load</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">dpp_uri_file</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">/etc/multiap/dpp_uris.json</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Path to the JSON file holding provisioned DPP enrollee URIs. When unset the historic default path is used.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">assoc_ctrl_file</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">/etc/multiap/cntrl_assoc_ctrl.json</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Path to the JSON file where the controller persists Client Association Control requests it sends. The default is intentionally distinct from the agent's /etc/multiap/assoc_ctrl.json so a colocated controller+agent does not pollute the agent's local view.</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_odd">
              <div class="td_row_odd">channel_plan</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">Channel planning and ACS configuration</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">false</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">no</div>
            </td>
            <td class="td_row_odd">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">acs</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enable Automatic Channel Selection (ACS) functionality</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">acs_timeout</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Interval for ACS recalculation. Value can be specified using suffix for seconds/minutes/hours/days. For eg. 60s/10m/2h/1d. If no suffix is provided, the value is treated as seconds. 0 means disabled</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">acs_skip_dfs</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Skip DFS channels when selecting best channel during ACS</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">acs_prevent_cac</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">true</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Prevent DFS CAC during ACS channel selection (only use available DFS channels)</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">acs_highest_bandwidth</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Use highest possible bandwidth during ACS channel selection</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">acs_scan_before_recalc</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">true</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Perform channel scan before ACS recalculation</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">preclear_dfs</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enable background DFS channel clearing (pre-CAC) functionality</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_even">
              <div class="td_row_even">sta_steering</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">STA Steer plugin configuration</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">true</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">no</div>
            </td>
            <td class="td_row_even">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">enabled</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enable this STA steering section, only one may be active at any given time. If multiple are enabled, the first section will take affect.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">steer_module</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">yes</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Unique name of the steering module. Should be same name as the library to be loaded, excluding .so affix</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">enable_sta_steer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enable STA steering when this section is loaded.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">enable_bsta_steer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">false</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Enable bSTA steering when this section is loaded.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">use_bcn_metrics</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Use beacon metric reports for steering decision.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">use_usta_metrics</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">false</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Use un-associated STA metrics for steering decision.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">bandsteer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Allow steering between different bands.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">diffsnr</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">8</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">RCPI improvement towards new AP required in order to trigger steering decision.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">rcpi_threshold_2g</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">70</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Default RCPI threshold to be set for 2.4GHz band.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">rcpi_threshold_5g</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">86</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Default RCPI threshold to be set for 5GHz band.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">rcpi_threshold_6g</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">86</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Default RCPI threshold to be set for 6GHz band.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">report_rcpi_threshold_2g</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">80</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Default reporting RCPI threshold to be set for 2.4GHz band.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">report_rcpi_threshold_5g</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">96</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Default reporting RCPI threshold to be set for 5GHz band.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">report_rcpi_threshold_6g</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">96</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Default reporting RCPI threshold to be set for 6GHz band.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">plugins_enabled</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enable steering plugins</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">plugins_policy</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">any</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Plugin policy: 'any' (steer when any plugin approves) or 'all' (steer when all plugins approve)</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">plugins</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">list</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">List of steering plugins</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">steer_exclude</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">list</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Global steering exclusion list for both BTM and controller mandated steering</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_odd">
              <div class="td_row_odd">ap</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">Wireless credentials to be configured</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">true</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">no</div>
            </td>
            <td class="td_row_odd">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">band</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">yes</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Band for which the credentials applies</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">ssid</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">SSID of the configured AP</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">encryption</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">sae-mixed</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Encryption for the credentials. Defaults to sae-mixed for fronthauls and sae for backhauls</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">key</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">yes</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Password for the SSID</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">vid</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">VLAN ID of the configured interface</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">type</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">fronthaul</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Interface type, may be set to fronthaul, backhaul or combined</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">disallow_bsta_profile</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">list</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">List of profiles to disallow connection over the interface</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">enabled</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">true</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">In the default use case, if option is set to false this section is not passed within an M2 to the agents. If vendor extensions are supported, the section is passed to the agents, but the agents supporting vendor extensions will start with this interface disabled.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">vendor_ie</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">list</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Pass any custom vendor extension as a part of the WSC M2.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">bridge</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Bridge interface name. Requires vendor extension CFLAG to be passed in the Multi-AP IE</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">mld_id</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Indiciates whether the interface is a part of an MLD. The value maps towards the ID of the mld section, if present.</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_even">
              <div class="td_row_even">qos</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">Represents controller specific QoS options</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">false</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">yes</div>
            </td>
            <td class="td_row_even">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">enabled</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Enable QoS or not</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_odd">
              <div class="td_row_odd">qos_rule</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">Represents QoS rules</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">true</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">no</div>
            </td>
            <td class="td_row_odd">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">id</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">yes</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Rule Identifier value</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">type</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">yes</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">dscp_pcp</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Rule type: dscp_pcp, mscs, scs or mgmt</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">precedence</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">254</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Rule Precedence value, higher number means higher priority</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">output</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">yes</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Rule output value</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">always_match</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">false</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Should rule always match?</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">qmid</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">QoS management ID of the entry (useful for 'mgmt' type)</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">bssid</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">BSS MAC address</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">sta</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">STA MAC address</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">dscp_pcp</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">list</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">List of 'dscp_min-dscp_max,pcp' or 'dscp,pcp' pairs</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">policy_type</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">QoS policy type</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_even">
              <div class="td_row_even">node</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">Represents an ieee1905 device in the network. Contains node-specific info and policies</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">true</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">no</div>
            </td>
            <td class="td_row_even">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">agent_id</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">yes</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">AL mac of the node represented by this section</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">primary_vid</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">1</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Currently not used and overriden by global option.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">primary_pcp</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Currently not used and overriden by global option.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">report_sta_assocfails</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Whether sta association fails shall be reported.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">report_sta_assocfails_rate</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Maximum frequency at which sta association fails shall be reported.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">report_metric_periodic</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">5</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">The interval at which AP Metrics shall be reported.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">report_scan</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">1</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Whether independent channel scan shall be reported.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">steer_exclude</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">list</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">List of client macaddresses to be excluded from local steering.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">steer_exclude_btm</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">list</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">List of client macaddresses to be excluded from BTM steering.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">steer_disallow</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">false</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Disallow steering to this node. OPTION NOT YET IMPLEMENTED</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">coordinated_cac</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Disallow coordinated CAC to this node. OPTION NOT YET IMPLEMENTED</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">traffic_separation</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">false</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Currently not used and overriden by global option.</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_odd">
              <div class="td_row_odd">radio</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">Represents a radio of a node.</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">true</div>
            </td>
            <td class="td_row_odd">
              <div class="td_row_odd">no</div>
            </td>
            <td class="td_row_odd">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">agent_id</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">yes</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">AL mac of the node which has this radio</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">macaddr</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">yes</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Mac address of the radio</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">band</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">yes</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">2, 5 or 6</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">steer_policy</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0 = agent initiated steering disallowed, 1 = agent initiated RCPI steering mandated, 2 = agent initiated RCPI based steering allowed</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">util_threshold</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Channel utilization threshold.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">rcpi_threshold</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Indicate RCPI threshold used for agent-initiated steering. Defaults to 86 for 5GHz and 70 for 2.4GHz</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">report_rcpi_threshold</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">RCPI threshold at which the agent will start sending unsolicited metric reporting to controller. 0 means do not report. Defaults to 96 for 5GHz and 80 for 2.4GHz</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">report_util_threshold</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">integer</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">0</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Threshold at which utilization will be reported.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">report_rcpi_hysteresis_margin</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Indicates a Margin value (in dB) used to smooth out RCPI threshold fluctuations.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">include_sta_stats</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">false</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Whether to include STA traffic stats TLV with the AP metrics response.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">include_sta_metric</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">false</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Whether to include associated STA link metrics TLV in the AP metrics response.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">include_wifi6_sta_status</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">boolean</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">false</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Inclusion policy of Associated Wi-Fi 6 STA Status Report TLV in the AP metrics response.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">punct_bitmap</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">WiFi 7 preamble puncturing bitmap. 4-character hex string where each bit represents a 20MHz subchannel: bit 0 = punctured (disabled), bit 1 = active. LSB maps to lowest frequency subchannel. Examples for 80MHz: 'FFFF' = no puncturing, 'FFFE' = lowest 20MHz punctured, 'FFF7' = highest 20MHz punctured</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">disallow_opclass</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">list</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">List of disallowed operating classes for the radio. Each list entry may specify an operating class alone or an operating class with a comma-separated list of disallowed channels. Format: '<opclass>' or '<opclass>:<channel1>,<channel2>,...'. If only the operating class is specified, all channels within that operating class are disallowed. If channels are specified, only those channels are disallowed for the given operating class. Examples: '83' (disallow entire operating class 83), '128:36,40,44' (disallow channels 36, 40, and 44 in operating class 128).</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
          <tr>
            <td class="td_row_even">
              <div class="td_row_even">mld</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">Section storing MLD credentials.</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">true</div>
            </td>
            <td class="td_row_even">
              <div class="td_row_even">no</div>
            </td>
            <td class="td_row_even">
              <table style="width:100%">
                <tbody>
                  <tr>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">name</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">type</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">required</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">default</div>
                    </td>
                    <td>
                      <div style="font-weight: bold; font-size: 14px">description</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">id</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">integer</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">yes</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">0</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Unique ID assigned to this MLD.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">ssid</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd"></div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">SSID used by all the links that are a part of this MLD.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">key</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">string</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even"></div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Password used by all links that are a part of this MLD.</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_odd">
                      <div class="td_row_odd">type</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">string</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">no</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">unknown</div>
                    </td>
                    <td class="td_row_odd">
                      <div class="td_row_odd">Human readable type of the interfaces belonging to the MLD (fronthaul/backhaul/combined).</div>
                    </td>
                  </tr>
                  <tr>
                    <td class="td_row_even">
                      <div class="td_row_even">enabled</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">boolean</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">no</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">true</div>
                    </td>
                    <td class="td_row_even">
                      <div class="td_row_even">Whether the MLD is enabled or not.</div>
                    </td>
                  </tr>
                </tbody>
              </table>
            </td>
          </tr>
        </tbody>
      </table>
    </td>
  </tr>
</tbody>