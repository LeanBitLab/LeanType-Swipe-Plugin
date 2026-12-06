# The host loads the entry class by name and calls it through the shared interface: keep both.
-keep interface helium314.keyboard.latin.gesture.ISwipeEngine { *; }
-keep class com.leanbitlab.leantype.swipe.plugin.SwipeEngineImpl {
    public <init>();
    public <methods>;
}
# JNI bridge
-keep class com.leanbitlab.leantype.swipe.plugin.SwipeJni {
    native <methods>;
}
-keepclasseswithmembernames class * {
    native <methods>;
}
-keepattributes *Annotation*,Signature,InnerClasses,EnclosingMethod
-keep class kotlin.jvm.internal.DefaultConstructorMarker { *; }
