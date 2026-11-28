package com.nareshagarwal.panchangkit.mobile

import android.content.Context
import com.nareshagarwal.panchangkit.core.PanchangConfig
import com.nareshagarwal.panchangkit.core.PanchangConfigCodec as Codec

/** Phone-side persistence. Plain SharedPreferences: five scalars do not need DataStore. */
class SettingsStore(context: Context) {
    private val prefs = context.applicationContext.getSharedPreferences(Codec.PREFS, Context.MODE_PRIVATE)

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
        prefs.edit()
            .putLong(Codec.KEY_LAT, c.latitude.toRawBits())
            .putLong(Codec.KEY_LON, c.longitude.toRawBits())
            .putInt(Codec.KEY_TRADITION, c.tradition.ordinal)
            .putString(Codec.KEY_LANG, c.language.code)
            .putString(Codec.KEY_PLACE, c.placeName)
            .apply()
    }
}
