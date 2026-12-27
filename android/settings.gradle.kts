pluginManagement {
    repositories {
        google()
        mavenCentral()
        gradlePluginPortal()
    }
}
dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        exclusiveContent {
            forRepository {
                ivy {
                    name = "SDL Android releases"
                    url = uri("https://github.com/libsdl-org/SDL/releases/download")
                    patternLayout { artifact("release-[revision]/[artifact]-devel-[revision]-android.[ext]") }
                    metadataSources { artifact() }
                }
            }
            filter { includeModule("org.libsdl", "SDL3") }
        }
        google()
        mavenCentral()
    }
}
rootProject.name = "Guitar Hero 2"
include(":app")
