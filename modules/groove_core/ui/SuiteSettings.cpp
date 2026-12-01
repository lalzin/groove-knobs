namespace gk
{
namespace
{
    // -1: not read yet, 0: off, 1: on
    std::atomic<int> reduceAnimationsCache { -1 };
} // namespace

std::unique_ptr<juce::PropertiesFile> SuiteSettings::open()
{
    // Same name in every plug-in (each binary has its own copy of this lock
    // object, but they all lock the same system-wide name)
    static juce::InterProcessLock lock ("LALZIN Groove Knobs settings");
    juce::PropertiesFile::Options o;
    o.applicationName = "Groove Knobs";
    o.folderName = "LALZIN";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    o.millisecondsBeforeSaving = 0;
    o.processLock = &lock;
    return std::make_unique<juce::PropertiesFile> (o);
}

bool SuiteSettings::reduceAnimations()
{
    int v = reduceAnimationsCache.load (std::memory_order_relaxed);
    if (v < 0)
    {
        v = open()->getBoolValue ("reduceAnimations", false) ? 1 : 0;
        reduceAnimationsCache.store (v, std::memory_order_relaxed);
    }
    return v == 1;
}

void SuiteSettings::setReduceAnimations (bool reduce)
{
    reduceAnimationsCache.store (reduce ? 1 : 0, std::memory_order_relaxed);
    auto s = open();
    s->setValue ("reduceAnimations", reduce);
    s->saveIfNeeded();
}
} // namespace gk
