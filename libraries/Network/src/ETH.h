/* ETH, by the header ESP32 sketches include for it. The class is
 * NetworkEthernet; <Network.h> declares the same object. The PHY is inside the
 * chip, so begin() takes no PHY type, address or pins. */
#pragma once
#include "Network.h"

#if !NETWORK_ETHERNET
#error "ETH.h: this chip has no Ethernet (ETH needs CH32V203RB, V208, V307, V317, V407, V467 or H417)"
#endif
