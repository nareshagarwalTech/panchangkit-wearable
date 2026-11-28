package com.nareshagarwal.panchangkit.core

/**
 * Keys shared by the phone (DataClient writer) and the watch (DataClient listener +
 * SharedPreferences). Keeping them in :core means the two apps cannot drift apart.
 */
object PanchangConfigCodec {
    const val DATA_PATH = "/panchangkit/config"
    const val PREFS = "panchangkit_config"
    const val KEY_LAT = "lat"
    const val KEY_LON = "lon"
    const val KEY_TRADITION = "tradition"
    const val KEY_LANG = "lang"
    const val KEY_PLACE = "place"
    const val KEY_UPDATED = "updated_at"

    fun toMap(c: PanchangConfig): Map<String, Any> = mapOf(
        KEY_LAT to c.latitude,
        KEY_LON to c.longitude,
        KEY_TRADITION to c.tradition.ordinal,
        KEY_LANG to c.language.code,
        KEY_PLACE to c.placeName,
    )

    fun fromValues(lat: Double, lon: Double, tradition: Int, lang: String?, place: String?): PanchangConfig =
        PanchangConfig(
            latitude = lat.coerceIn(-90.0, 90.0),
            longitude = lon.coerceIn(-180.0, 180.0),
            tradition = Tradition.entries.getOrElse(tradition) { Tradition.AMANTA },
            language = PanchangLanguage.fromCode(lang),
            placeName = place.orEmpty(),
        )
}
