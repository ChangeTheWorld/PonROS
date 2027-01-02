# Shared default Wi-Fi configuration for all PonROS Wi-Fi devices.
# Renames radios by band to 2.4G / 5G, configures default SSIDs PonROS / PonROS_5G
# with passphrase 12345678, and bridges them into the default LAN bridge.

:local wifiWait 0
:while (([:len [/interface wifi radio find]] < 1) && ($wifiWait < 20)) do={
    :delay 1s
    :set wifiWait ($wifiWait + 1)
}
:if ([:len [/interface wifi radio find]] = 1) do={
    :delay 3s
}

:local count2g 0
:local count5g 0
:local hasBridge ([:len [/interface bridge find where name="bridge"]] > 0)

:foreach r in=[/interface wifi radio find] do={
    :local ifName [/interface wifi radio get $r interface]
    :local bands [:tostr [/interface wifi radio get $r bands]]
    :local targetName ""
    :local targetSsid ""
    :local targetBand ""
    :local targetWidth ""

    :if ($bands ~ "5ghz-") do={
        :set count5g ($count5g + 1)
        :if ($count5g = 1) do={
            :set targetName "5G"
            :set targetSsid "PonROS_5G"
        } else={
            :set targetName ("5G-" . $count5g)
            :set targetSsid ("PonROS_5G-" . $count5g)
        }
        :if ($bands ~ "5ghz-be") do={
            :set targetBand "5ghz-be"
        } else={
            :if ($bands ~ "5ghz-ax") do={
                :set targetBand "5ghz-ax"
            } else={
                :if ($bands ~ "5ghz-ac") do={
                    :set targetBand "5ghz-ac"
                } else={
                    :set targetBand "5ghz-n"
                }
            }
        }
        :if ($bands ~ "20/40/80mhz") do={
            :set targetWidth "20/40/80mhz"
        }
    } else={
        :if ($bands ~ "2ghz-") do={
            :set count2g ($count2g + 1)
            :if ($count2g = 1) do={
                :set targetName "2.4G"
                :set targetSsid "PonROS"
            } else={
                :set targetName ("2.4G-" . $count2g)
                :set targetSsid ("PonROS-" . $count2g)
            }
            :if ($bands ~ "2ghz-be") do={
                :set targetBand "2ghz-be"
            } else={
                :if ($bands ~ "2ghz-ax") do={
                    :set targetBand "2ghz-ax"
                } else={
                    :set targetBand "2ghz-n"
                }
            }
        }
    }

    :if ([:len $targetName] > 0) do={
        :do { /interface wifi unset [find where name=$ifName] mld-interface } on-error={}
        /interface wifi set [find where name=$ifName] \
            name=$targetName \
            configuration.mode=ap \
            configuration.ssid=$targetSsid \
            configuration.country=China \
            security.authentication-types=wpa2-psk,wpa3-psk \
            security.passphrase="12345678" \
            channel.band=$targetBand \
            disabled=no
        :if ([:len $targetWidth] > 0) do={
            /interface wifi set [find where name=$targetName] channel.width=$targetWidth
        }
        :if ($hasBridge && ([:len [/interface bridge port find where interface=$targetName]] = 0)) do={
            /interface bridge port add bridge=bridge interface=$targetName comment="defconf"
        }
    }
}
