idf_component_register(
    SRCS "main.c" "race.c" "olp_tx.c" "link.c" "gate.c" "store.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_wifi esp_netif esp_event esp_timer nvs_flash driver lwip)
