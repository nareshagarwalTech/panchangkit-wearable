package com.nareshagarwal.panchangkit.wear

import android.content.Context
import com.nareshagarwal.panchangkit.core.PanchangConfig
import com.nareshagarwal.panchangkit.core.PanchangConfigCodec as Codec

/** Watch-side copy of the configuration last synced from the phone. */
class WearConfigStore(context: Context) {
    private val prefs = context.applicationContext.getSharedPreferences(Codec.PREFS, Context.MODE_PRIVATE)

    /** Falls back to New Delhi until the phone has synced once. */
    fun load(): PanchangConfig =
        if (!prefs.contains(Codec.KEY_LAT)) {
            PanchangConfig.NEW_DELHI
        } else {
            Codec.fromValues(
                lat = Double.fromBits(prefs.getLong(Codec.KEY_LAT, 0)),
                lon = Double.fromBits(prefs.getLong(Codec.KEY_LON, 0)),
                tradition = prefs.getInt(Codec.KEY_TRADITION, 0),
                lang = prefs.getString(Codec.KEY_LANG, null),
                place = prefs.getString(Codec.KEY_PLACE, null),
            )
        }

    fun save(c: PanchangConfig) {
        // commit(): the complication refresh that follows must read the new values.
        prefs.edit()
            .putLong(Codec.KEY_LAT, c.latitude.toRawBits())
            .putLong(Codec.KEY_LON, c.longitude.toRawBits())
            .putInt(Codec.KEY_TRADITION, c.tradition.ordinal)
            .putString(Codec.KEY_LANG, c.language.code)
            .putString(Codec.KEY_PLACE, c.placeName)
            .commit()
    }
}
