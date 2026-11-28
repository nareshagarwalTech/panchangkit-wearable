package com.nareshagarwal.panchangkit.mobile

import android.content.Context
import com.google.android.gms.wearable.PutDataMapRequest
import com.google.android.gms.wearable.Wearable
import com.nareshagarwal.panchangkit.core.PanchangConfig
import com.nareshagarwal.panchangkit.core.PanchangConfigCodec as Codec
import kotlinx.coroutines.tasks.await

/** Pushes the configuration to every paired watch through the Wearable Data Layer. */
object WatchSync {

    /** @return number of reachable watch nodes, or a failure if Play services rejected the write. */
    suspend fun push(context: Context, config: PanchangConfig): Result<Int> = runCatching {
        val request = PutDataMapRequest.create(Codec.DATA_PATH).apply {
            dataMap.putDouble(Codec.KEY_LAT, config.latitude)
            dataMap.putDouble(Codec.KEY_LON, config.longitude)
            dataMap.putInt(Codec.KEY_TRADITION, config.tradition.ordinal)
            dataMap.putString(Codec.KEY_LANG, config.language.code)
            dataMap.putString(Codec.KEY_PLACE, config.placeName)
            // DataItems are de-duplicated by content; the timestamp forces delivery of a re-sync.
            dataMap.putLong(Codec.KEY_UPDATED, System.currentTimeMillis())
        }.asPutDataRequest().setUrgent()

        Wearable.getDataClient(context).putDataItem(request).await()
        Wearable.getNodeClient(context).connectedNodes.await().size
    }
}
