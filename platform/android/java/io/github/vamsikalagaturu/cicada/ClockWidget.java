package io.github.vamsikalagaturu.cicada;

import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.Context;

/* One class per widget in the picker; Widgets builds them all */
public class ClockWidget extends AppWidgetProvider {
    @Override
    public void onUpdate(Context c, AppWidgetManager mgr, int[] ids) {
        Widgets.refreshAll(c);
    }
}
