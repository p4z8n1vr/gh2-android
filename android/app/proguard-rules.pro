# SDL looks up activities, surfaces and controller callbacks by their Java names.
-keep class org.libsdl.app.** { *; }
-keep class com.p4z8n1vr.gh2.GameActivity { *; }
# libmain.so exports JNI names built from the package, class and method names.
-keepclasseswithmembers,includedescriptorclasses class com.p4z8n1vr.gh2.** {
    native <methods>;
}
