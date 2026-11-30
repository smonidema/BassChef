#include "ChefView.h"
#include "BinaryData.h"
#include <cmath>
#include <algorithm>

namespace
{
    constexpr int   frameSize = 192;                       // each sprite cell is 192x192
    constexpr float thresholds[] = { 0.16f, 0.34f, 0.54f, 0.74f };  // stage boundaries
    constexpr float fpsPerStage[] = { 4.0f, 7.0f, 7.0f, 11.0f, 0.0f };

    const char* stageNames[] = { "CHILL", "STROLL", "COOKING", "RUSH!", "JUMP!!" };

    const juce::Colour stageColours[] = {
        juce::Colour (0xff7fd1ff), juce::Colour (0xff8cf28c), juce::Colour (0xffffd84a),
        juce::Colour (0xffff9a3c), juce::Colour (0xffff4fa0)
    };
}

std::vector<juce::Image> ChefView::loadStrip (const void* data, int size, int fs)
{
    std::vector<juce::Image> frames;
    auto strip = juce::ImageCache::getFromMemory (data, size);
    if (! strip.isValid())
        return frames;

    for (int x = 0; x + fs <= strip.getWidth(); x += fs)
        frames.push_back (strip.getClippedImage ({ x, 0, fs, fs }));

    return frames;
}

ChefView::ChefView()
{
    anims[Chill]   = loadStrip (BinaryData::idle_png, BinaryData::idle_pngSize, frameSize);
    anims[Stroll]  = loadStrip (BinaryData::walk_png, BinaryData::walk_pngSize, frameSize);
    anims[Cooking] = loadStrip (BinaryData::stir_png, BinaryData::stir_pngSize, frameSize);
    anims[Rush]    = loadStrip (BinaryData::run_png,  BinaryData::run_pngSize,  frameSize);
    anims[Jump]    = loadStrip (BinaryData::jump_png, BinaryData::jump_pngSize, frameSize);

    setOpaque (true);
}

void ChefView::update (float dt, float bassLevel, float boost01, float appliedDb)
{
    dt = juce::jlimit (0.0f, 0.1f, dt);
    time += dt;
    boostKnob = boost01;

    // ---- 1. How loud is the bass right now? (0..1)
    const float db = bassLevel > 1.0e-5f ? 20.0f * std::log10 (bassLevel) : -100.0f;
    level01 = juce::jmap (juce::jlimit (-42.0f, -6.0f, db), -42.0f, -6.0f, 0.0f, 1.0f);

    // ---- 2. Kick / hit detection from the rise of the bass envelope
    const float rise = level01 - prevLevel;
    prevLevel = level01;
    pulse *= std::exp (-dt * 7.0f);
    pulse = juce::jmax (pulse, juce::jlimit (0.0f, 1.0f, rise * 4.0f));

    hitCooldown -= dt;
    const bool hit = rise > 0.08f && hitCooldown <= 0.0f;
    if (hit)
        hitCooldown = 0.15f;

    // ---- 3. Intensity = bass level x how much it is boosted
    shownDb += (appliedDb - shownDb) * juce::jmin (1.0f, dt * 8.0f);
    const float applied01   = juce::jlimit (0.0f, 1.0f, appliedDb / 18.0f);
    const float boostFactor = 0.5f * boost01 + 0.5f * applied01;
    const float target = juce::jlimit (0.0f, 1.0f,
                           std::pow (level01, 0.7f) * (0.12f + 0.88f * boostFactor) * 1.1f);

    const float rate = target > intensity ? dt / 0.25f : dt / 0.9f;   // rise fast, fall slowly
    intensity += (target - intensity) * juce::jmin (1.0f, rate);

    // ---- 4. Choose a stage (with hysteresis so it doesn't flicker)
    int newStage = stage;
    while (newStage < Jump  && intensity > thresholds[newStage] + 0.03f)      ++newStage;
    while (newStage > Chill && intensity < thresholds[newStage - 1] - 0.05f)  --newStage;

    if (newStage != stage)
    {
        stage = newStage;
        phase = 0.0f;
        frame = 0;
        if (stage != Jump)
        {
            airborne = false;
            jumpY = jumpVel = 0.0f;
        }
    }

    // ---- 5. Advance animation
    if (stage == Jump)
    {
        constexpr float gravity = 14.0f;   // in "jump heights" per second^2

        if (airborne)
        {
            jumpVel -= gravity * dt;
            jumpY   += jumpVel * dt;
            if (jumpY <= 0.0f)
            {
                jumpY = 0.0f; jumpVel = 0.0f; airborne = false;
                groundTimer = 0.0f;
                pulse = juce::jmax (pulse, 0.6f);             // landing squash
                rings.push_back ({ 10.0f, 0.8f });
            }
            frame = 2;
        }
        else if (crouchTimer > 0.0f)
        {
            crouchTimer -= dt;
            frame = 0;
            if (crouchTimer <= 0.0f)
            {
                const float h = 0.35f + 0.65f * level01;      // harder bass -> higher jump
                jumpVel = std::sqrt (2.0f * gravity * h);
                airborne = true;
            }
        }
        else
        {
            groundTimer += dt;
            frame = 1;
            if (hit || groundTimer > 0.5f)
                crouchTimer = 0.07f;
        }
    }
    else
    {
        const auto& a = anims[(size_t) stage];
        if (! a.empty())
        {
            const float speed = fpsPerStage[stage] * (0.7f + 0.8f * intensity);
            phase += dt * speed;
            frame = (int) phase % (int) a.size();
        }
    }

    // ---- 6. Effects: shockwave rings, screen shake
    if (hit && stage >= Cooking)
        rings.push_back ({ 10.0f, 0.4f + 0.5f * intensity });

    for (auto& r : rings)
    {
        r.radius += dt * (220.0f + 200.0f * intensity);
        r.alpha  -= dt * 1.6f;
    }
    rings.erase (std::remove_if (rings.begin(), rings.end(), [] (const Ring& r) { return r.alpha <= 0.0f; }),
                 rings.end());

    const float shakeAmt = stage >= Rush ? pulse * (3.0f + 5.0f * intensity) : 0.0f;
    shake = { (rng.nextFloat() * 2.0f - 1.0f) * shakeAmt, (rng.nextFloat() * 2.0f - 1.0f) * shakeAmt * 0.5f };

    repaint();
}

const juce::Image& ChefView::currentFrame() const
{
    static const juce::Image empty;
    const auto& a = anims[(size_t) stage];
    if (a.empty())
        return empty;
    return a[(size_t) juce::jlimit (0, (int) a.size() - 1, frame)];
}

void ChefView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float w = b.getWidth(), h = b.getHeight();
    const float floorY = h - 46.0f;
    const auto accent = stageColours[stage];

    g.saveState();
    g.addTransform (juce::AffineTransform::translation (shake.x, shake.y));

    // ---------- kitchen background
    const auto wallTop = juce::Colour (0xff1c1230).interpolatedWith (accent, 0.10f + 0.25f * pulse * intensity);
    g.setGradientFill (juce::ColourGradient (wallTop, 0, 0, juce::Colour (0xff2c1d46), 0, floorY, false));
    g.fillRect (b.withBottom (floorY).expanded (10.0f, 10.0f));

    // wall tiles
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    for (float x = -10.0f; x < w + 10.0f; x += 32.0f)  g.fillRect (x, -10.0f, 2.0f, floorY + 10.0f);
    for (float y = 0.0f;   y < floorY;     y += 32.0f) g.fillRect (-10.0f, y, w + 20.0f, 2.0f);

    // checker floor
    const int tile = 24;
    for (int ty = 0; ty * tile < (int) (h - floorY) + 12; ++ty)
        for (int tx = -1; tx * tile < (int) w + 12; ++tx)
        {
            g.setColour (((tx + ty) & 1) ? juce::Colour (0xff3a2a52) : juce::Colour (0xff2a1d3c));
            g.fillRect ((float) (tx * tile), floorY + (float) (ty * tile), (float) tile, (float) tile);
        }
    g.setColour (juce::Colours::black);
    g.fillRect (-10.0f, floorY - 2.0f, w + 20.0f, 4.0f);

    // ---------- character placement
    const float cx = w * 0.45f;
    const float scale = (h * 0.52f / (float) frameSize) * (1.0f + 0.25f * intensity);   // bigger with more bass
    const float drawH = (float) frameSize * scale;
    const float maxJump = juce::jmax (40.0f, floorY - drawH * 0.92f - 8.0f);

    float yOff = 0.0f;
    if (stage == Stroll || stage == Rush)
        yOff = std::abs (std::sin (phase * juce::MathConstants<float>::pi / 3.0f)) * (3.0f + 10.0f * intensity);
    else if (stage == Jump)
        yOff = jumpY * maxJump;

    // shockwave rings on the floor
    for (auto& r : rings)
    {
        g.setColour (accent.withAlpha (juce::jlimit (0.0f, 1.0f, r.alpha)));
        g.drawEllipse (cx - r.radius, floorY - r.radius * 0.18f, r.radius * 2.0f, r.radius * 0.36f, 3.0f);
    }

    // shadow (shrinks while airborne)
    const float shadowW = drawH * 0.55f * (1.0f - 0.5f * juce::jlimit (0.0f, 1.0f, yOff / maxJump));
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (cx - shadowW * 0.5f, floorY - 7.0f, shadowW, 12.0f);

    // squash & stretch on every bass hit
    const float squash = pulse * (0.04f + 0.12f * intensity);
    const float sx = scale * (1.0f + squash);
    const float sy = scale * (1.0f - squash);

    const auto& img = currentFrame();
    if (img.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);   // crisp pixel art
        const auto t = juce::AffineTransform::scale (sx, sy)
                         .translated (cx - (float) frameSize * sx * 0.5f,
                                      floorY + 4.0f * sy - (float) frameSize * sy - yOff);
        g.setOpacity (1.0f);
        g.drawImageTransformed (img, t, false);
    }

    g.restoreState();

    // ---------- HUD: stage name
    auto mono = juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 26.0f, juce::Font::bold));
    g.setFont (mono);
    const juce::String name (stageNames[stage]);
    g.setColour (juce::Colours::black);
    g.drawText (name, 18, 16, 260, 30, juce::Justification::left);
    g.setColour (accent);
    g.drawText (name, 16, 14, 260, 30, juce::Justification::left);

    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain)));
    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.drawText ("ACTION " + juce::String (juce::roundToInt (intensity * 100.0f)) + "%",
                16, 44, 200, 18, juce::Justification::left);

    // stage pips
    for (int i = 0; i < NumStages; ++i)
    {
        g.setColour (i <= stage ? stageColours[i] : juce::Colours::white.withAlpha (0.15f));
        g.fillRect (16.0f + (float) i * 18.0f, 66.0f, 14.0f, 6.0f);
    }

    // ---------- HUD: bass meter (right side)
    const int segs = 14;
    const float mx = w - 34.0f, mTop = 18.0f, mBottom = floorY - 14.0f;
    const float segH = (mBottom - mTop) / (float) segs;
    const int lit = juce::roundToInt (level01 * (float) segs);
    for (int i = 0; i < segs; ++i)
    {
        const float y = mBottom - (float) (i + 1) * segH;
        const float f = (float) i / (float) (segs - 1);
        auto c = f < 0.6f ? juce::Colour (0xff5be37d) : (f < 0.85f ? juce::Colour (0xffffd84a) : juce::Colour (0xffff4f6a));
        g.setColour (i < lit ? c : c.withAlpha (0.12f));
        g.fillRect (mx, y + 1.0f, 18.0f, segH - 2.0f);
    }
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::bold)));
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawText ("BASS", (int) mx - 12, (int) mBottom + 2, 44, 14, juce::Justification::centred);

    const float dbShown = juce::jmax (0.0f, shownDb);
    g.setColour (accent);
    g.drawText ("+" + juce::String (dbShown, 1) + "dB", (int) mx - 70, (int) mTop - 2, 64, 16,
                juce::Justification::right);

    // frame
    g.setColour (juce::Colours::black);
    g.drawRect (getLocalBounds(), 3);
}
