package com.nareshagarwal.panchangkit.wear

import android.content.ComponentName
import androidx.wear.watchface.complications.datasource.ComplicationDataSourceUpdateRequester
import com.google.android.gms.wearable.DataEvent
import com.google.android.gms.wearable.DataEventBuffer
import com.google.android.gms.wearable.DataMapItem
import com.google.android.gms.wearable.WearableListenerService
import com.nareshagarwal.panchangkit.core.PanchangConfigCodec as Codec

/** DataClient sync target: stores the phone's configuration, then refreshes every complication. */
class ConfigListenerService : WearableListenerService() {

    override fun onDataChanged(events: DataEventBuffer) {
        var changed = false
        for (event in events) {
            if (event.type != DataEvent.TYPE_CHANGED || event.dataItem.uri.path != Codec.DATA_PATH) continue
            val map = DataMapItem.fromDataItem(event.dataItem).dataMap
            if (!map.containsKey(Codec.KEY_LAT) || !map.containsKey(Codec.KEY_LON)) continue
            WearConfigStore(this).save(
                Codec.fromValues(
                    lat = map.getDouble(Codec.KEY_LAT),
                    lon = map.getDouble(Codec.KEY_LON),
                    tradition = map.getInt(Codec.KEY_TRADITION, 0),
                    lang = map.getString(Codec.KEY_LANG),
                    place = map.getString(Codec.KEY_PLACE),
                ),
            )
            changed = true
        }
        if (changed) {
            ComplicationDataSourceUpdateRequester
                .create(this, ComponentName(this, PanchangComplicationService::class.java))
                .requestUpdateAll()
        }
    }
}
