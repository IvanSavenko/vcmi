package eu.vcmi.vcmi;

import android.app.ActivityManager;
import android.os.Bundle;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;

/**
 * Opened from browser via vcmi://lobby-auth link once lobby sign-in is done, brings running game back to foreground.
 */
public class ActivityLobbyAuthReturn extends AppCompatActivity
{
    @Override
    protected void onCreate(@Nullable final Bundle savedInstanceState)
    {
        super.onCreate(savedInstanceState);

        // game is not started from here - sign-in result is useful only to game that requested it
        final ActivityManager activityManager = getSystemService(ActivityManager.class);
        for (final ActivityManager.AppTask task : activityManager.getAppTasks())
        {
            if (task.getTaskInfo().id != getTaskId())
            {
                task.moveToFront();
                break;
            }
        }
        finish();
    }
}
