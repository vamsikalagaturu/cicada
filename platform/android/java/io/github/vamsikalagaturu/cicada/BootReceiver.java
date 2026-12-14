package io.github.vamsikalagaturu.cicada;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/* AlarmManager forgets everything on reboot, and when exact alarms are granted or revoked; widgets show the old
 * build's drawings after an update until they are sent again */
public class BootReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context c, Intent i) {
        Alarms.channels(c);
        Alarms.sync(c);
        Widgets.refreshAll(c);
    }
}
