
#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <sstream>
#include <cmath>
#include <iostream>
#include <algorithm>
#include <deque>
#include <cstdlib>
#include <ctime>

// High-level game states for menu flow.
enum GameState {
    MENU,
    PLAYING,
    PAUSED,
    LEVEL_COMPLETE,
    GAME_OVER
};

// Which menu screen is currently displayed.
enum MenuPage {
    MAIN_MENU,
    MAP_PAGE,
    SETTINGS_PAGE,
    INSTRUCTIONS_PAGE,
    SHOP_PAGE
};

// Platform tile used for collision (optionally textured and optionally breakable).
struct Platform {
    sf::RectangleShape shape;
    const sf::Texture* texture;
    bool breakable;
    float breakTimer;

    // Construct a coloured platform tile.
    Platform(float x, float y, float w, float h, sf::Color color, bool canBreak = false)
        : texture(nullptr), breakable(canBreak), breakTimer(0)
    {
        shape.setPosition(x, y);
        shape.setSize(sf::Vector2f(w, h));
        shape.setOutlineThickness(2);
        shape.setOutlineColor(sf::Color(0, 0, 0, 120));
        shape.setFillColor(color);
    }

    // Construct a textured platform tile.
    Platform(float x, float y, float w, float h, const sf::Texture* tex, bool canBreak = false)
        : texture(tex), breakable(canBreak), breakTimer(0)
    {
        shape.setPosition(x, y);
        shape.setSize(sf::Vector2f(w, h));
        if (texture) shape.setTexture(texture);
    }
};

// Collectible diamond that bobs up and down and can be picked up by the player.
struct Diamond {
    sf::Sprite sprite;
    const sf::Texture* texture;
    bool collected;
    float animOffset;
    sf::Vector2f basePos;

    // Create and scale the diamond sprite.
    Diamond(float x, float y, const sf::Texture* tex)
        : texture(tex), collected(false), animOffset(0.f), basePos(x, y)
    {
        if (texture) {
            sprite.setTexture(*texture);
            sf::FloatRect b = sprite.getLocalBounds();
            float targetHeight = 26.f;
            float scale = targetHeight / b.height;
            sprite.setScale(scale, scale);
            sprite.setPosition(x, y);
        }
    }

    // Update bobbing animation.
    void update() {
        animOffset += 0.05f;
        float yOffset = std::sin(animOffset) * 5;
        sprite.setPosition(basePos.x, basePos.y + yOffset);
    }

    // Bounds used for pickup collision checks.
    sf::FloatRect getBounds() const {
        return sprite.getGlobalBounds();
    }

    // Draw only if not collected.
    void draw(sf::RenderWindow& window) {
        if (!collected) window.draw(sprite);
    }
};

// Enemy that patrols left/right, optionally swims vertically, and cycles animation frames.
struct Enemy {
    sf::Sprite sprite;
    sf::Vector2f position;
    float speed;
    int direction;
    float minX, maxX;

    const std::vector<sf::Texture>* textures;
    int currentFrame;

    float frameTimer;
    float baseScale;
    float frameStep;

    float baseY;
    float swimTimer;
    bool  verticalSwim;
    float verticalRange;

    // Initialise enemy movement bounds, animation textures, and optional vertical swim.
    Enemy(float x, float y, float spd, float min, float max,
        const std::vector<sf::Texture>* texPtr,
        bool vSwim = false,
        float vRange = 0.f)
        : position(x, y),
        speed(spd),
        direction(1),
        minX(min),
        maxX(max),
        textures(texPtr),
        currentFrame(0),
        frameTimer(0.f),
        baseScale(1.f),
        frameStep(0.15f),
        baseY(y),
        swimTimer(0.f),
        verticalSwim(vSwim),
        verticalRange(vRange)
    {
        if (textures && !textures->empty()) sprite.setTexture((*textures)[0]);
        sprite.setPosition(position);
    }

    // Move/patrol, apply vertical motion (optional), flip direction, and advance animation frames.
    void update() {
        position.x += direction * speed;
        if (position.x <= minX || position.x >= maxX) direction *= -1;

        if (verticalSwim) {
            swimTimer += 0.08f;
            position.y = baseY + std::sin(swimTimer) * verticalRange;
        }
        else {
            position.y += std::sin(position.x * 0.01f) * 0.2f;
        }

        sprite.setPosition(position);

        if (textures && !textures->empty()) {
            float sx = (direction > 0 ? -baseScale : baseScale);
            sprite.setScale(sx, baseScale);
        }

        frameTimer += frameStep;
        if (frameTimer >= 1.f) {
            frameTimer = 0.f;
            if (textures && !textures->empty()) {
                currentFrame = (currentFrame + 1) % static_cast<int>(textures->size());
                sprite.setTexture((*textures)[currentFrame], true);
            }
        }
    }

    // Render enemy.
    void draw(sf::RenderWindow& window) {
        window.draw(sprite);
    }

    // Bounds for collision with player.
    sf::FloatRect getBounds() const {
        return sprite.getGlobalBounds();
    }
};

// Hammer pickup that enables the player to complete the level.
struct Hammer {
    sf::Sprite sprite;
    const sf::Texture* texture;
    sf::Vector2f position;
    bool collected;

    // Create and scale hammer sprite.
    Hammer(float x, float y, const sf::Texture* tex)
        : texture(tex), position(x, y), collected(false)
    {
        if (texture) {
            sprite.setTexture(*texture);
            sf::FloatRect b = sprite.getLocalBounds();
            float targetHeight = 65.f;
            float scale = targetHeight / b.height;
            sprite.setScale(scale, scale);
            sprite.setPosition(position);
        }
    }

    // Bounds for pickup collision.
    sf::FloatRect getBounds() const {
        return sprite.getGlobalBounds();
    }

    // Render hammer.
    void draw(sf::RenderWindow& window) {
        window.draw(sprite);
    }
};

// Falling icicle hazard that triggers above the player and respawns after leaving the screen.
struct Icicle {
    sf::ConvexShape shape;
    sf::Vector2f position;
    sf::Vector2f velocity;
    bool falling;
    float fallTimer;
    float resetTimer;
    float startY;

    // Build the triangle shape and initialise timers/state.
    Icicle(float x, float y)
        : position(x, y), velocity(0, 0), falling(false),
        fallTimer(60), resetTimer(0), startY(y)
    {
        shape.setPointCount(3);
        shape.setPoint(0, sf::Vector2f(0, 0));
        shape.setPoint(1, sf::Vector2f(8, 0));
        shape.setPoint(2, sf::Vector2f(4, 30));
        shape.setPosition(position);
        shape.setFillColor(sf::Color(200, 230, 255));
        shape.setOutlineThickness(1);
        shape.setOutlineColor(sf::Color(150, 200, 255));
    }

    // Arm if player is near, then fall with acceleration; reset after leaving the screen.
    void update(sf::FloatRect playerBounds) {
        if (!falling && resetTimer <= 0) {
            if (std::abs(playerBounds.left - position.x) < 40 && playerBounds.top < position.y) {
                fallTimer--;
                if (fallTimer <= 0) falling = true;
            }
            else {
                fallTimer = 60;
            }
        }

        if (falling) {
            velocity.y += 0.8f;
            position.y += velocity.y;
            shape.setPosition(position);

            if (position.y > 650) {
                falling = false;
                resetTimer = 300;
                position.y = startY;
                velocity.y = 0;
                fallTimer = 60;
                shape.setPosition(position);
            }
        }

        if (resetTimer > 0) resetTimer--;
    }

    // Bounds for collision with player.
    sf::FloatRect getBounds() const {
        return shape.getGlobalBounds();
    }
};

// Chasing enemy that follows the player's trail using simplified platformer physics.
struct Chaser {
    sf::Sprite sprite;
    const sf::Texture* texture = nullptr;

    sf::Vector2f startPos;
    sf::Vector2f position;
    sf::Vector2f velocity;

    bool active = false;
    bool grounded = false;

    float speed = 3.2f;
    float jumpPower = -11.f;
    float w = 32.f;
    float h = 46.f;

    // Initialise sprite scaling/origin and reset chase state.
    void init(const sf::Texture* tex, float x, float y, float targetHeight = 70.f) {
        texture = tex;
        startPos = { x, y };
        position = startPos;
        velocity = { 0.f, 0.f };
        active = false;
        grounded = false;

        if (texture) {
            sprite.setTexture(*texture);
            sf::FloatRect b = sprite.getLocalBounds();
            float scale = targetHeight / b.height;
            sprite.setScale(scale, scale);
            sprite.setOrigin(b.width / 2.f, b.height / 2.f);
        }
        sprite.setPosition(position);
    }

    // Reset to start position and clear physics flags.
    void reset() {
        position = startPos;
        velocity = { 0.f, 0.f };
        active = false;
        grounded = false;
        sprite.setPosition(position);
    }

    // Hitbox used for collision checks.
    sf::FloatRect getBounds() const {
        return sf::FloatRect(position.x, position.y, w, h);
    }

    // Draw the sprite aligned to the hitbox centre.
    void draw(sf::RenderWindow& window) {
        sprite.setPosition(position.x + w / 2.f, position.y + h / 2.f);
        window.draw(sprite);
    }

    // Chase a target position using horizontal steering and jump attempts, with platform collision resolution.
    void updateChase(const sf::Vector2f& targetPos,
        const std::vector<Platform>& platforms,
        float gravity)
    {
        if (!active) return;

        float dx = targetPos.x - position.x;
        velocity.x = 0.f;
        if (std::fabs(dx) > 6.f) velocity.x = (dx > 0.f ? speed : -speed);

        if (grounded && (targetPos.y + 10.f) < position.y) {
            velocity.y = jumpPower;
            grounded = false;
        }

        position.x += velocity.x;

        for (const auto& p : platforms) {
            sf::FloatRect b = getBounds();
            sf::FloatRect pb = p.shape.getGlobalBounds();
            if (b.intersects(pb)) {
                if (velocity.x > 0) position.x = pb.left - b.width;
                else if (velocity.x < 0) position.x = pb.left + pb.width;
            }
        }

        velocity.y += gravity;
        float vyBefore = velocity.y;
        position.y += velocity.y;

        grounded = false;

        for (const auto& p : platforms) {
            sf::FloatRect b = getBounds();
            sf::FloatRect pb = p.shape.getGlobalBounds();
            if (b.intersects(pb)) {
                if (vyBefore > 0) {
                    position.y = pb.top - b.height;
                    velocity.y = 0.f;
                    grounded = true;
                }
                else if (vyBefore < 0) {
                    position.y = pb.top + pb.height;
                    velocity.y = 0.f;
                }
            }
        }
    }
};

// Optional hazard (currently not used by the main loop) that drops when triggered and then resets.
struct FallingRock {
    sf::CircleShape shape;
    sf::Vector2f position;
    sf::Vector2f velocity;
    bool active;
    bool triggered;
    float resetTimer;
    float startY;

    // Create the rock visual and initialise state.
    FallingRock(float x, float y)
        : position(x, y), velocity(0, 0),
        active(false), triggered(false), resetTimer(0), startY(y)
    {
        shape.setRadius(12);
        shape.setFillColor(sf::Color(100, 100, 100));
        shape.setOutlineThickness(2);
        shape.setOutlineColor(sf::Color(70, 70, 70));
        shape.setPosition(position);
    }

    // Trigger based on player proximity, simulate fall, and reset when off-screen.
    void update(sf::FloatRect playerBounds) {
        if (!triggered && resetTimer <= 0) {
            if (std::abs(playerBounds.left - position.x) < 40 && playerBounds.top > position.y) {
                triggered = true;
                active = true;
            }
        }

        if (active) {
            velocity.y += 0.5f;
            position.y += velocity.y;
            shape.setPosition(position);

            if (position.y > 650) {
                active = false;
                triggered = false;
                resetTimer = 240;
                position.y = startY;
                velocity.y = 0;
                shape.setPosition(position);
            }
        }

        if (resetTimer > 0) resetTimer--;
    }

    // Bounds for collision checks.
    sf::FloatRect getBounds() const {
        return shape.getGlobalBounds();
    }
};

// Animated lava pool rectangle (currently drawn if present in lavaPools vector).
struct LavaPool {
    sf::RectangleShape shape;
    sf::Vector2f position;
    float animOffset;

    // Create a simple lava strip.
    LavaPool(float x, float y, float w) : position(x, y), animOffset(0) {
        shape.setSize(sf::Vector2f(w, 30));
        shape.setPosition(position);
        shape.setFillColor(sf::Color(255, 100, 0));
    }

    // Animate the lava color using a sine wave.
    void update() {
        animOffset += 0.1f;
        sf::Color lavaColor(255, static_cast<sf::Uint8>(100 + std::sin(animOffset) * 50), 0);
        shape.setFillColor(lavaColor);
    }

    // Bounds for collision checks.
    sf::FloatRect getBounds() const {
        return shape.getGlobalBounds();
    }
};

// Player character with physics state, animation state, and fallback shape rendering.
class Player {
public:
    sf::Sprite sprite;
    const std::vector<sf::Texture>* animTextures;
    int currentFrame;
    float frameTimer;
    int facingDir;

    enum AnimState { IDLE, RUNNING, JUMPING };
    AnimState animState;

    float spriteBaseScale;

    sf::RectangleShape body;
    sf::RectangleShape hat;
    sf::CircleShape head;
    sf::RectangleShape eyeLeft;
    sf::RectangleShape eyeRight;
    sf::RectangleShape mustacheLeft;
    sf::RectangleShape mustacheRight;
    sf::RectangleShape legLeft;
    sf::RectangleShape legRight;

    sf::Vector2f position;
    sf::Vector2f velocity;
    float speed;
    float jumpPower;
    bool grounded;
    bool hasHammer;
    float animTimer;

    // Initialise player state and build the fallback shape-based character.
    Player(float x, float y)
        : animTextures(nullptr),
        currentFrame(0),
        frameTimer(0.f),
        facingDir(1),
        animState(IDLE),
        spriteBaseScale(0.6f),
        position(x, y),
        velocity(0.f, 0.f),
        speed(4.0f),
        jumpPower(-12.0f),
        grounded(false),
        hasHammer(false),
        animTimer(0.f)
    {
        body.setSize(sf::Vector2f(24, 28));
        body.setFillColor(sf::Color::Red);

        head.setRadius(14);
        head.setFillColor(sf::Color(255, 220, 177));

        hat.setSize(sf::Vector2f(28, 8));
        hat.setFillColor(sf::Color::Red);

        eyeLeft.setSize(sf::Vector2f(4, 4));
        eyeLeft.setFillColor(sf::Color::Black);
        eyeRight.setSize(sf::Vector2f(4, 4));
        eyeRight.setFillColor(sf::Color::Black);

        mustacheLeft.setSize(sf::Vector2f(8, 3));
        mustacheLeft.setFillColor(sf::Color(101, 67, 33));
        mustacheRight.setSize(sf::Vector2f(8, 3));
        mustacheRight.setFillColor(sf::Color(101, 67, 33));

        legLeft.setSize(sf::Vector2f(10, 6));
        legLeft.setFillColor(sf::Color(50, 50, 200));
        legRight.setSize(sf::Vector2f(10, 6));
        legRight.setFillColor(sf::Color(50, 50, 200));

        updatePosition();
    }

    // Attach an animation texture set and configure sprite origin for flipping/scaling.
    void setAnimationTextures(const std::vector<sf::Texture>* texPtr) {
        animTextures = texPtr;
        currentFrame = 0;
        frameTimer = 0.f;

        if (animTextures && !animTextures->empty()) {
            sprite.setTexture((*animTextures)[0]);
            sf::FloatRect b = sprite.getLocalBounds();
            sprite.setOrigin(b.width / 2.f, b.height);
        }
    }

    // Sync visuals to physics position and choose animation frame based on movement state.
    void updatePosition() {
        animTimer += 0.15f;
        float legOffset = grounded ? std::sin(animTimer) * 2 : 0;

        body.setPosition(position.x + 8, position.y + 18);
        head.setPosition(position.x + 4, position.y - 4);
        hat.setPosition(position.x + 2, position.y - 10);
        eyeLeft.setPosition(position.x + 10, position.y + 4);
        eyeRight.setPosition(position.x + 18, position.y + 4);
        mustacheLeft.setPosition(position.x + 6, position.y + 12);
        mustacheRight.setPosition(position.x + 18, position.y + 12);
        legLeft.setPosition(position.x + 8, position.y + 40 + legOffset);
        legRight.setPosition(position.x + 22, position.y + 40 - legOffset);

        if (!animTextures || animTextures->empty()) return;

        sprite.setPosition(position.x + 16.f, position.y + 46.f);

        if (!grounded) animState = JUMPING;
        else if (std::fabs(velocity.x) > 0.1f) animState = RUNNING;
        else animState = IDLE;

        sprite.setScale((facingDir > 0 ? 1.f : -1.f) * spriteBaseScale, spriteBaseScale);

        const int idleFrame = 0;
        const int runStart = 1;
        const int runEnd = 4;
        const int jumpFrame = 5;

        switch (animState) {
        case IDLE:
            if (currentFrame != idleFrame) {
                currentFrame = idleFrame;
                sprite.setTexture((*animTextures)[currentFrame], true);
            }
            break;

        case RUNNING:
            frameTimer += 0.2f;
            if (frameTimer >= 1.f) {
                frameTimer = 0.f;
                if (currentFrame < runStart || currentFrame > runEnd) currentFrame = runStart;
                else currentFrame++;

                if (currentFrame > runEnd) currentFrame = runStart;
                sprite.setTexture((*animTextures)[currentFrame], true);
            }
            break;

        case JUMPING:
            if (currentFrame != jumpFrame) {
                currentFrame = jumpFrame;
                sprite.setTexture((*animTextures)[currentFrame], true);
            }
            break;
        }
    }

    // Player hitbox used for physics/collisions.
    sf::FloatRect getBounds() const {
        return sf::FloatRect(position.x, position.y, 32, 46);
    }

    // Draw animated sprite if available; otherwise draw fallback shapes.
    void draw(sf::RenderWindow& window) {
        if (animTextures && !animTextures->empty()) {
            window.draw(sprite);
        }
        else {
            window.draw(legLeft);
            window.draw(legRight);
            window.draw(body);
            window.draw(head);
            window.draw(hat);
            window.draw(eyeLeft);
            window.draw(eyeRight);
            window.draw(mustacheLeft);
            window.draw(mustacheRight);
        }
    }

    // Reset player state at a new spawn point.
    void reset(float x, float y) {
        position = sf::Vector2f(x, y);
        velocity = sf::Vector2f(0, 0);
        grounded = false;
        hasHammer = false;
        facingDir = 1;
        animState = IDLE;
        currentFrame = 0;
        frameTimer = 0.f;
        updatePosition();
    }
};

// Main game class that owns assets, UI, levels, player, and runs the game loop.
class Game {
private:
    // Core render objects and player.
    sf::RenderWindow window;
    sf::View view;
    Player player;

    // World entities and collections.
    std::vector<Platform> platforms;
    std::vector<Diamond> diamonds;
    std::vector<Enemy> enemies;
    std::vector<Icicle> icicles;
    std::deque<sf::Vector2f> playerTrail;
    std::vector<LavaPool> lavaPools;
    std::vector<FallingRock> fallingRocks;

    // Level objectives and UI shapes.
    Hammer* hammer;
    sf::RectangleShape exitDoor;
    sf::RectangleShape exitButton;

    // Game state and scoring.
    GameState state;
    MenuPage menuPage;
    int currentLevel;
    int lives;
    int diamondsCollected;
    int score;

    // UI style and physics tuning.
    sf::Font font;
    bool fontLoaded;
    sf::Color bgColor;
    float friction;

    // Global constants for movement and window sizing.
    const float GRAVITY = 0.5f;
    const int WINDOW_WIDTH = 800;
    const int WINDOW_HEIGHT = 600;

    // Textures and load flags for items, blocks, characters, and backgrounds.
    sf::Texture axeTexture;
    bool axeLoaded = false;

    sf::Texture diamondTexture;
    bool diamondLoaded = false;

    sf::Texture diamondTexture2;
    bool diamond2Loaded = false;

    sf::Texture iceBlockTexture;
    bool iceBlockLoaded = false;

    sf::Texture seaweedTexture;
    bool seaweedLoaded = false;

    sf::Texture lavaTexture;
    bool lavaLoaded = false;

    sf::Texture chaserTexture;
    bool chaserLoaded = false;
    Chaser chaser;

    sf::Texture bgTextures[4];
    sf::Sprite  bgSprites[4];
    bool bgLoaded[4] = { false, false, false, false };

    // World sizing constants used for camera clamping and layout.
    const float WORLD_WIDTH = 2400.f;
    const float GROUND_Y = 568.f;

    // Menu button shapes and layout container.
    sf::RectangleShape startButton;
    sf::RectangleShape instructionsButton;
    sf::RectangleShape mapButton;
    sf::RectangleShape settingsButton;
    sf::RectangleShape shopButton;
    sf::RectangleShape backButton;
    sf::RectangleShape menuPanel;

    // Door exit texture and load flag.
    sf::Texture doorTexture;
    bool doorLoaded = false;

    // Enemy/player animation texture lists and load flags.
    std::vector<sf::Texture> batTextures;
    bool batsLoaded = false;

    std::vector<sf::Texture> fishTextures;
    bool fishLoaded = false;

    std::vector<sf::Texture> playerTextures;
    bool playerAnimLoaded = false;

    // Audio settings state (UI only; no SFML audio wired in here).
    int musicVolume = 100;
    bool musicMuted = false;

    // Settings page buttons for adjusting volume.
    sf::RectangleShape volDownButton;
    sf::RectangleShape volUpButton;
    sf::RectangleShape muteButton;

    // Menu animation parameters.
    float menuAnimTime;
    float titleBounce;
    float glowPulse;

    // Particle definition and storage for animated menu background.
    struct MenuParticle {
        sf::CircleShape shape;
        sf::Vector2f velocity;
        float lifetime;
        float maxLifetime;
        float rotation;
        float rotationSpeed;
    };
    std::vector<MenuParticle> menuParticles;

    // Decorative floating diamonds used in the animated menu background.
    struct FloatingDiamond {
        sf::CircleShape shape;
        sf::Vector2f position;
        float angle;
        float speed;
        float bobOffset;
    };
    std::vector<FloatingDiamond> floatingDiamonds;

    // Build the animated menu particles/diamonds with randomised properties.
    void initMenuParticles() {
        menuParticles.clear();

        for (int i = 0; i < 80; i++) {
            MenuParticle p;

            float radius = 1.f + static_cast<float>(rand() % 4);
            p.shape.setRadius(radius);
            p.shape.setOrigin(radius, radius);

            int colorType = rand() % 4;
            if (colorType == 0) p.shape.setFillColor(sf::Color(255, 215, 0, 80 + rand() % 120));
            else if (colorType == 1) p.shape.setFillColor(sf::Color(100, 200, 255, 60 + rand() % 100));
            else if (colorType == 2) p.shape.setFillColor(sf::Color(255, 100, 150, 60 + rand() % 100));
            else p.shape.setFillColor(sf::Color(150, 255, 150, 60 + rand() % 100));

            p.shape.setPosition(
                static_cast<float>(rand() % WINDOW_WIDTH),
                static_cast<float>(rand() % WINDOW_HEIGHT)
            );

            p.velocity = sf::Vector2f(
                -0.5f + static_cast<float>(rand() % 100) / 100.f,
                -0.3f - static_cast<float>(rand() % 150) / 100.f
            );

            p.maxLifetime = 150.f + static_cast<float>(rand() % 180);
            p.lifetime = static_cast<float>(rand() % 150);
            p.rotation = 0.f;
            p.rotationSpeed = -2.f + static_cast<float>(rand() % 400) / 100.f;

            menuParticles.push_back(p);
        }

        floatingDiamonds.clear();
        for (int i = 0; i < 12; i++) {
            FloatingDiamond d;

            d.shape.setRadius(6.f);
            d.shape.setPointCount(4);
            d.shape.setFillColor(sf::Color(255, 215, 0, 150));
            d.shape.setOutlineThickness(1.f);
            d.shape.setOutlineColor(sf::Color(200, 180, 0, 200));

            d.position = sf::Vector2f(
                static_cast<float>(rand() % WINDOW_WIDTH),
                static_cast<float>(rand() % WINDOW_HEIGHT)
            );

            d.angle = static_cast<float>(rand() % 360);
            d.speed = 0.3f + static_cast<float>(rand() % 50) / 100.f;
            d.bobOffset = static_cast<float>(rand() % 100) / 10.f;

            d.shape.setOrigin(6.f, 6.f);
            d.shape.setPosition(d.position);

            floatingDiamonds.push_back(d);
        }
    }

    // Advance menu animation time and update particle/diamond movement, wrapping, and fades.
    void updateMenuAnimation() {
        menuAnimTime += 0.016f;

        titleBounce = std::sin(menuAnimTime * 2.f) * 5.f;
        glowPulse = 150.f + std::sin(menuAnimTime * 3.f) * 50.f;

        for (auto& p : menuParticles) {
            p.shape.move(p.velocity);
            p.lifetime++;
            p.rotation += p.rotationSpeed;
            p.shape.setRotation(p.rotation);

            if (p.lifetime > p.maxLifetime) {
                p.lifetime = 0.f;
                p.shape.setPosition(
                    static_cast<float>(rand() % WINDOW_WIDTH),
                    static_cast<float>(WINDOW_HEIGHT + 20)
                );
            }

            if (p.shape.getPosition().y < -20) {
                p.shape.setPosition(
                    static_cast<float>(rand() % WINDOW_WIDTH),
                    static_cast<float>(WINDOW_HEIGHT + 20)
                );
                p.lifetime = 0.f;
            }

            float alpha = 255.f * (1.f - p.lifetime / p.maxLifetime);
            sf::Color c = p.shape.getFillColor();
            c.a = static_cast<sf::Uint8>(std::max(0.f, std::min(alpha, 200.f)));
            p.shape.setFillColor(c);
        }

        for (auto& d : floatingDiamonds) {
            d.angle += d.speed;

            d.position.y += std::sin(d.angle + d.bobOffset) * 0.5f;
            d.position.x += std::cos(d.angle * 0.5f) * 0.3f;

            if (d.position.y < -20 || d.position.y > WINDOW_HEIGHT + 20 ||
                d.position.x < -20 || d.position.x > WINDOW_WIDTH + 20) {
                d.position = sf::Vector2f(
                    static_cast<float>(rand() % WINDOW_WIDTH),
                    static_cast<float>(rand() % WINDOW_HEIGHT)
                );
            }

            d.shape.setPosition(d.position);
            d.shape.setRotation(d.angle * 10.f);
        }
    }

    // Build platforms/enemies/pickups/hazards for the current level and set player/chaser spawn points.
    void buildCommonLevelLayout() {
        platforms.clear();
        diamonds.clear();
        enemies.clear();
        icicles.clear();
        lavaPools.clear();
        fallingRocks.clear();

        delete hammer;
        hammer = nullptr;

        // Level 4 layout (lava platforms + chaser) and early return to avoid building Levels 1–3.
        if (currentLevel == 4) {
            playerTrail.clear();

            bgColor = sf::Color(10, 0, 20);
            friction = 0.85f;

            if (!lavaLoaded) {
                if (lavaTexture.loadFromFile("tiles/lava.png")) lavaLoaded = true;
                else std::cout << "Failed to load tiles/lava.png\n";
            }

            const sf::Texture* platTex = lavaLoaded ? &lavaTexture : nullptr;
            float blockH = 24.f;

            auto addLavaPlatform = [&](float x, float y, float w) {
                if (platTex) platforms.emplace_back(x, y, w, blockH, platTex);
                else platforms.emplace_back(x, y, w, blockH, sf::Color(200, 80, 20));
                platforms.back().shape.setOutlineThickness(2);
                platforms.back().shape.setOutlineColor(sf::Color::Black);
                };

            addLavaPlatform(0.f, 340.f, 340.f);
            addLavaPlatform(470.f, 290.f, 170.f);
            addLavaPlatform(760.f, 360.f, 160.f);
            addLavaPlatform(1040.f, 300.f, 170.f);
            addLavaPlatform(1330.f, 260.f, 160.f);
            addLavaPlatform(1605.f, 330.f, 190.f);
            addLavaPlatform(1910.f, 290.f, 220.f);

            if (axeLoaded) hammer = new Hammer(1080.f, 300.f - 70.f, &axeTexture);

            float doorWidth = 40.f;
            float doorHeight = 70.f;

            float doorX = 1910.f + (220.f / 2.f) - (doorWidth / 2.f);
            float doorY = 290.f - doorHeight;

            exitDoor.setSize(sf::Vector2f(doorWidth, doorHeight));
            if (doorLoaded) {
                exitDoor.setTexture(&doorTexture);
                exitDoor.setTextureRect(sf::IntRect(0, 0, doorTexture.getSize().x, doorTexture.getSize().y));
            }
            else {
                exitDoor.setFillColor(sf::Color(255, 215, 0));
            }
            exitDoor.setPosition(doorX, doorY);

            player.reset(140.f, 340.f - 46.f);

            if (chaserLoaded) chaser.init(&chaserTexture, 70.f, 340.f - 46.f, 75.f);
            else { chaser.reset(); playerTrail.clear(); }

            return;
        }

        // Common setup for Levels 1–3 (background colour + friction).
        bgColor = (currentLevel == 2) ? sf::Color(10, 20, 40) : sf::Color(20, 10, 30);
        friction = 0.85f;

        float blockSize = 32.f;

        // Helpers to add various platform tiles with automatic ice texture support in Level 2.
        auto addBlock = [&](int gx, int gy, sf::Color color = sf::Color(60, 40, 40)) {
            float x = gx * blockSize;
            float y = gy * blockSize;
            if (currentLevel == 2 && iceBlockLoaded) platforms.emplace_back(x, y, blockSize, blockSize, &iceBlockTexture);
            else platforms.emplace_back(x, y, blockSize, blockSize, color);
            };

        auto addMainPlatform = [&](float x, float y, sf::Color color = sf::Color(90, 70, 70)) {
            if (currentLevel == 2 && iceBlockLoaded) platforms.emplace_back(x, y, blockSize, blockSize, &iceBlockTexture);
            else platforms.emplace_back(x, y, blockSize, blockSize, color);
            };

        auto addPathTile = [&](int gx, int heightOffset, sf::Color color = sf::Color(80, 55, 55)) {
            float basePathY = GROUND_Y - blockSize;
            float x = gx * blockSize;
            float y = basePathY - heightOffset * blockSize;
            if (currentLevel == 2 && iceBlockLoaded) platforms.emplace_back(x, y, blockSize, blockSize, &iceBlockTexture);
            else platforms.emplace_back(x, y, blockSize, blockSize, color);
            };

        auto addIcicleWithBlock = [&](int gx, int gy) {
            addBlock(gx, gy);
            float x = gx * blockSize + (blockSize / 2.f) - 4.f;
            float y = (gy + 1) * blockSize;
            icicles.emplace_back(x, y);
            };

        // Ground row across the whole world width.
        for (int gx = 0; gx < static_cast<int>(WORLD_WIDTH / blockSize); ++gx) {
            float x = gx * blockSize;
            if (currentLevel == 2 && iceBlockLoaded) platforms.emplace_back(x, GROUND_Y, blockSize, blockSize, &iceBlockTexture);
            else platforms.emplace_back(x, GROUND_Y, blockSize, blockSize, sf::Color(60, 40, 40));
        }

        // Load diamond textures (and choose variant for Level 2).
        if (diamondTexture.loadFromFile("tiles/diamond.png")) diamondLoaded = true;
        if (diamondTexture2.loadFromFile("tiles/diamond2.png")) diamond2Loaded = true;
        else std::cout << "Failed to load tiles/diamond2.png\n";

        const sf::Texture* diamondTexToUse =
            (currentLevel == 2 && diamond2Loaded) ? &diamondTexture2 : &diamondTexture;

        // Decorative ceiling blocks.
        {
            sf::Color ceilingColor1(45, 30, 60);
            sf::Color ceilingColor2(55, 35, 70);

            for (int gx = 0; gx < static_cast<int>(WORLD_WIDTH / blockSize); ++gx) addBlock(gx, 0, ceilingColor1);
            for (int gx = 0; gx < static_cast<int>(WORLD_WIDTH / blockSize); ++gx) {
                if (gx % 4 == 1) continue;
                addBlock(gx, 1, ceilingColor2);
            }
        }

        // Height presets for platform placement.
        float h1 = GROUND_Y - 60.f;
        float h2 = GROUND_Y - 120.f;
        float h3 = GROUND_Y - 180.f;

        sf::Color pathColor(80, 55, 55);

        // Level-specific platform layouts (Levels 1 and 2).
        if (currentLevel == 1) {
            for (int gx = 1; gx <= 6; ++gx)  addBlock(gx, 16, pathColor);
            for (int gx = 7; gx <= 12; ++gx) addBlock(gx, 15, pathColor);
            for (int gx = 13; gx <= 18; ++gx) addBlock(gx, 14, pathColor);
            for (int gx = 19; gx <= 22; ++gx) addBlock(gx, 15, pathColor);
            for (int gx = 23; gx <= 26; ++gx) addBlock(gx, 16, pathColor);

            addMainPlatform(1080.f, h1);
            addMainPlatform(1230.f, h2);

            addMainPlatform(1564.f, h2);
            addMainPlatform(1740.f, h1);
            addMainPlatform(1900.f, h2);
            addMainPlatform(2060.f, h1);

            addMainPlatform(700.f, h3, sf::Color(110, 80, 90));
            addMainPlatform(1600.f, h3, sf::Color(110, 80, 90));
        }
        else if (currentLevel == 2) {
            addMainPlatform(400.f, h1);
            addMainPlatform(520.f, h2);
            addMainPlatform(640.f, h1);

            addMainPlatform(950.f, h2);
            addMainPlatform(1030.f, h3);
            addMainPlatform(1150.f, h2);

            addMainPlatform(1500.f, h2);
            addMainPlatform(1650.f, h3);
            addMainPlatform(1820.f, h2);
            addMainPlatform(1980.f, h1);

            addMainPlatform(1350.f, h3, sf::Color(110, 80, 90));
        }

        // Extra block clusters and pillars for traversal/variation.
        for (int c = 0; c < 25; ++c) addBlock(c, 0);
        for (int c = 3; c <= 7; ++c) addBlock(c, 1);
        for (int c = 12; c <= 17; ++c) addBlock(c, 1);
        for (int c = 20; c <= 23; ++c) addBlock(c, 1);

        addBlock(5, 2); addBlock(5, 3);
        addBlock(14, 2); addBlock(14, 3);
        addBlock(21, 2); addBlock(21, 3);

        for (int c = 25; c < 50; ++c) addBlock(c, 0);
        for (int c = 28; c <= 32; ++c) addBlock(c, 1);
        for (int c = 40; c <= 44; ++c) addBlock(c, 1);

        for (int c = 10; c <= 13; ++c) addBlock(c, 8);
        for (int c = 35; c <= 38; ++c) addBlock(c, 9);

        // Path tiles (Level 1 is flat; Level 2 has height changes).
        {
            if (currentLevel == 1) {
                float pathY = GROUND_Y - blockSize;
                float pathEndX = WORLD_WIDTH - blockSize;
                for (float x = 0.f; x <= pathEndX; x += blockSize) {
                    platforms.emplace_back(x, pathY, blockSize, blockSize, pathColor);
                }
            }
            else if (currentLevel == 2) {
                for (int gx = 0; gx <= 8; ++gx) addPathTile(gx, 0);
                for (int gx = 9; gx <= 13; ++gx) addPathTile(gx, 1);
                for (int gx = 15; gx <= 20; ++gx) addPathTile(gx, 0);
                for (int gx = 21; gx <= 24; ++gx) addPathTile(gx, 2);
                for (int gx = 26; gx <= 32; ++gx) addPathTile(gx, 1);
                for (int gx = 33; gx <= 70; ++gx) addPathTile(gx, 0);
            }
        }

        // Add an ice “edge” near the end for Level 2
        if (currentLevel == 2 && iceBlockLoaded) {
            float yPath = GROUND_Y - blockSize;
            float yGround = GROUND_Y;
            for (int i = 1; i <= 3; ++i) {
                float x = WORLD_WIDTH - i * blockSize;
                platforms.emplace_back(x, yPath, blockSize, blockSize, &iceBlockTexture);
                platforms.emplace_back(x, yGround, blockSize, blockSize, &iceBlockTexture);
            }
        }

        // Right-side wall to prevent leaving the world.
        {
            int wallCol = static_cast<int>((WORLD_WIDTH - 32.f) / 32.f);
            sf::Color wallColor(60, 40, 40);
            for (int gy = 0; gy <= 16; ++gy) addBlock(wallCol, gy, wallColor);
        }

        // Diamond placements across platforms.
        diamonds.emplace_back(320.f + 4.f, h2 - 40.f, diamondTexToUse);
        diamonds.emplace_back(600.f + 4.f, h2 - 40.f, diamondTexToUse);
        diamonds.emplace_back(930.f + 4.f, h2 - 40.f, diamondTexToUse);
        diamonds.emplace_back(1230.f + 4.f, h2 - 40.f, diamondTexToUse);
        diamonds.emplace_back(1420.f + 4.f, h1 - 40.f, diamondTexToUse);
        diamonds.emplace_back(1580.f + 4.f, h2 - 40.f, diamondTexToUse);
        diamonds.emplace_back(1900.f + 4.f, h2 - 40.f, diamondTexToUse);
        diamonds.emplace_back(2060.f + 4.f, h1 - 40.f, diamondTexToUse);
        diamonds.emplace_back(700.f + 4.f, h3 - 40.f, diamondTexToUse);
        diamonds.emplace_back(1600.f + 4.f, h3 - 40.f, diamondTexToUse);

        // Spawn enemies based on level theme (bats for 1/2, fish for 3).
        if (currentLevel == 1) {
            enemies.emplace_back(550.f, h2 - 40.f, 1.0f, 480.f, 720.f, &batTextures);
            enemies.emplace_back(1150.f, h2 - 40.f, 1.2f, 1080.f, 1350.f, &batTextures);
            enemies.emplace_back(1850.f, h2 - 80.f, 1.0f, 1780.f, 2100.f, &batTextures);
        }
        else if (currentLevel == 2) {
            enemies.emplace_back(520.f, h2 - 50.f, 1.5f, 380.f, 680.f, &batTextures);
            enemies.emplace_back(1030.f, h3 - 50.f, 1.6f, 940.f, 1180.f, &batTextures);
            enemies.emplace_back(1600.f, h2 - 40.f, 1.7f, 1480.f, 1760.f, &batTextures);
            enemies.emplace_back(1900.f, h2 - 60.f, 1.8f, 1820.f, 2140.f, &batTextures);
        }
        else if (currentLevel == 3 && fishLoaded) {
            auto addFish = [&](float x, float y, float spd, float minX, float maxX, float vRange) {
                enemies.emplace_back(x, y, spd, minX, maxX, &fishTextures, true, vRange);
                enemies.back().baseScale = 0.35f;
                enemies.back().frameStep = 0.07f;
                };
            addFish(600.f, 360.f, 2.4f, 500.f, 900.f, 40.f);
            addFish(1200.f, 400.f, 2.6f, 1100.f, 1500.f, 50.f);
            addFish(1800.f, 350.f, 2.8f, 1700.f, 2150.f, 45.f);
        }

        // Icicle traps only in Level 2.
        if (currentLevel == 2) {
            addIcicleWithBlock(6, 2);
            addIcicleWithBlock(12, 3);
            addIcicleWithBlock(18, 3);
            addIcicleWithBlock(24, 2);
            addIcicleWithBlock(30, 3);
            addIcicleWithBlock(36, 3);
            addIcicleWithBlock(42, 2);
        }

        // Choose hammer placement per level.
        float hammerX = 1100.f;
        float hammerY = h2 - 30.f;
        if (currentLevel == 2) { hammerX = 1600.f; hammerY = h3 - 30.f; }
        else if (currentLevel == 3) { hammerX = 1200.f; hammerY = 340.f; }

        if (axeLoaded) hammer = new Hammer(hammerX, hammerY, &axeTexture);

        // Ensure lava texture is available (used elsewhere, but kept here as in your file).
        if (lavaTexture.loadFromFile("tiles/lava.png")) lavaLoaded = true;
        else std::cout << "Failed to load tiles/lava.png\n";

        // Place the exit door near the end of the world.
        float doorWidth = 40.f;
        float doorHeight = 70.f;
        float doorX = WORLD_WIDTH - 72.f;
        float doorY = (GROUND_Y - doorHeight) - 32.f;

        exitDoor.setSize(sf::Vector2f(doorWidth, doorHeight));
        if (doorLoaded) {
            exitDoor.setTexture(&doorTexture);
            exitDoor.setTextureRect(sf::IntRect(0, 0, doorTexture.getSize().x, doorTexture.getSize().y));
        }
        else {
            exitDoor.setFillColor(sf::Color(255, 215, 0));
        }
        exitDoor.setPosition(doorX, doorY);

        // Override Level 3 with an underwater arena made of dirt/seaweed borders.
        if (currentLevel == 3) {
            platforms.clear();

            float blockSize2 = 32.f;
            int cols = static_cast<int>(WORLD_WIDTH / blockSize2);

            auto addSeaweedBlock = [&](float x, float y, bool flip = false) {
                if (seaweedLoaded) {
                    platforms.emplace_back(x, y, blockSize2, blockSize2, &seaweedTexture);
                    Platform& p = platforms.back();
                    p.shape.setScale(1.f, 1.6f);

                    if (flip) {
                        p.shape.setOrigin(0.f, blockSize2);
                        p.shape.setScale(1.f, -1.6f);
                        p.shape.setPosition(x, y);
                    }
                }
                else {
                    platforms.emplace_back(x, y, blockSize2, blockSize2, sf::Color(60, 40, 40));
                }
                };

            auto addDirtBlock = [&](float x, float y) {
                platforms.emplace_back(x, y, blockSize2, blockSize2, sf::Color(80, 55, 55));
                };

            for (int gx = 0; gx < cols; ++gx) addDirtBlock(gx * blockSize2, 0.f);
            for (int gx = 0; gx < cols; ++gx) addSeaweedBlock(gx * blockSize2, blockSize2, true);
            for (int gx = 0; gx < cols; ++gx) addSeaweedBlock(gx * blockSize2, GROUND_Y - blockSize2);
            for (int gx = 0; gx < cols; ++gx) addDirtBlock(gx * blockSize2, GROUND_Y);
        }

        // Final player spawn for Levels 1–3.
        player.reset(50.f, GROUND_Y - 60.f);
    }

public:
    // Construct the game, load assets, set up menu UI, and initialise menu animation state.
    Game()
        : window(sf::VideoMode(800, 600), "Oreo Escape - Cave Adventure"),
        view(sf::FloatRect(0.f, 0.f, 800.f, 600.f)),
        player(100, 300),
        state(MENU),
        menuPage(MAIN_MENU),
        currentLevel(1),
        lives(3),
        diamondsCollected(0),
        score(0),
        hammer(nullptr),
        fontLoaded(false),
        friction(0.85f),
        menuAnimTime(0.f),
        titleBounce(0.f),
        glowPulse(150.f)
    {
        window.setFramerateLimit(60);

        // Load and scale background images for each level.
        for (int i = 0; i < 4; i++) {
            std::string filename = "tiles/background" + std::to_string(i + 1) + ".png";
            if (bgTextures[i].loadFromFile(filename)) {
                bgLoaded[i] = true;
                bgSprites[i].setTexture(bgTextures[i]);

                sf::Vector2u texSize = bgTextures[i].getSize();
                float scaleX = WINDOW_WIDTH / static_cast<float>(texSize.x);
                float scaleY = WINDOW_HEIGHT / static_cast<float>(texSize.y);
                bgSprites[i].setScale(scaleX, scaleY);
                bgSprites[i].setPosition(0.f, 0.f);
            }
            else {
                std::cout << "Failed to load " << filename << "\n";
            }
        }

        // Load a font from common paths so text can render across machines.
        fontLoaded = font.loadFromFile("arial.ttf") ||
            font.loadFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf") ||
            font.loadFromFile("C:/Windows/Fonts/arial.ttf");

        // Load bat animation frames.
        for (int i = 1; i <= 9; ++i) {
            sf::Texture tex;
            std::string fileName = "tiles/bat" + std::to_string(i) + ".png";
            if (!tex.loadFromFile(fileName)) { std::cout << "Failed to load " << fileName << "\n"; break; }
            batTextures.push_back(tex);
        }
        batsLoaded = (batTextures.size() == 9);

        // Load fish animation frames.
        for (int i = 1; i <= 6; ++i) {
            sf::Texture tex;
            std::string fileName = "tiles/fish" + std::to_string(i) + ".png";
            if (!tex.loadFromFile(fileName)) { std::cout << "Failed to load " << fileName << "\n"; break; }
            fishTextures.push_back(tex);
        }
        fishLoaded = (fishTextures.size() == 6);

        // Load player animation frames and apply if complete.
        for (int i = 1; i <= 6; ++i) {
            sf::Texture tex;
            std::string fileName = "tiles/character" + std::to_string(i) + ".png";
            if (!tex.loadFromFile(fileName)) { std::cout << "Failed to load " << fileName << "\n"; break; }
            playerTextures.push_back(tex);
        }
        playerAnimLoaded = (playerTextures.size() == 6);
        if (playerAnimLoaded) player.setAnimationTextures(&playerTextures);

        // Load item/exit/chaser textures.
        if (axeTexture.loadFromFile("tiles/axe.png")) axeLoaded = true;
        else std::cout << "Failed to load tiles/axe.png\n";

        if (doorTexture.loadFromFile("tiles/door.png")) doorLoaded = true;
        else std::cout << "Failed to load tiles/door.png\n";

        if (iceBlockTexture.loadFromFile("tiles/iceBlock.png")) iceBlockLoaded = true;

        if (seaweedTexture.loadFromFile("tiles/seaweed.png")) seaweedLoaded = true;
        else std::cout << "Failed to load tiles/seaweed.png\n";

        if (chaserTexture.loadFromFile("tiles/fireCharacter.png")) chaserLoaded = true;
        else std::cout << "Failed to load tiles/fireCharacter.png\n";

        // Set default camera view centre.
        view.setCenter(400.f, 300.f);

        // Create menu UI panel and buttons (rectangles used for hover/click hitboxes).
        menuPanel.setSize(sf::Vector2f(360.f, 360.f));
        menuPanel.setPosition(220.f, 160.f);
        menuPanel.setFillColor(sf::Color(0, 0, 0, 180));
        menuPanel.setOutlineThickness(3.f);
        menuPanel.setOutlineColor(sf::Color(255, 215, 0));

        mapButton.setSize(sf::Vector2f(260, 40));
        mapButton.setPosition(270, 190);
        mapButton.setFillColor(sf::Color(60, 90, 140));
        mapButton.setOutlineThickness(2.f);
        mapButton.setOutlineColor(sf::Color(20, 30, 60));

        settingsButton.setSize(sf::Vector2f(260, 40));
        settingsButton.setPosition(270, 240);
        settingsButton.setFillColor(sf::Color(60, 90, 140));
        settingsButton.setOutlineThickness(2.f);
        settingsButton.setOutlineColor(sf::Color(20, 30, 60));

        instructionsButton.setSize(sf::Vector2f(260, 40));
        instructionsButton.setPosition(270, 290);
        instructionsButton.setFillColor(sf::Color(60, 90, 140));
        instructionsButton.setOutlineThickness(2.f);
        instructionsButton.setOutlineColor(sf::Color(20, 30, 60));

        shopButton.setSize(sf::Vector2f(260, 40));
        shopButton.setPosition(270, 340);
        shopButton.setFillColor(sf::Color(60, 90, 140));
        shopButton.setOutlineThickness(2.f);
        shopButton.setOutlineColor(sf::Color(20, 30, 60));

        startButton.setSize(sf::Vector2f(260, 50));
        startButton.setPosition(270, 400);
        startButton.setFillColor(sf::Color(255, 180, 0));
        startButton.setOutlineThickness(2.f);
        startButton.setOutlineColor(sf::Color(130, 90, 0));

        backButton.setSize(sf::Vector2f(120.f, 35.f));
        backButton.setPosition(40.f, 520.f);
        backButton.setFillColor(sf::Color(80, 80, 80));
        backButton.setOutlineThickness(2.f);
        backButton.setOutlineColor(sf::Color(200, 200, 200));

        exitButton.setSize(sf::Vector2f(260.f, 40.f));
        exitButton.setPosition(270.f, 470.f);
        exitButton.setFillColor(sf::Color(160, 60, 60));
        exitButton.setOutlineThickness(3.f);
        exitButton.setOutlineColor(sf::Color(255, 120, 120));

        volDownButton.setSize(sf::Vector2f(50.f, 35.f));
        volDownButton.setPosition(200.f, 380.f);
        volDownButton.setFillColor(sf::Color(60, 90, 140));
        volDownButton.setOutlineThickness(3.f);
        volDownButton.setOutlineColor(sf::Color(100, 150, 220));

        volUpButton.setSize(sf::Vector2f(50.f, 35.f));
        volUpButton.setPosition(260.f, 380.f);
        volUpButton.setFillColor(sf::Color(60, 90, 140));
        volUpButton.setOutlineThickness(3.f);
        volUpButton.setOutlineColor(sf::Color(100, 150, 220));

        muteButton.setSize(sf::Vector2f(120.f, 35.f));
        muteButton.setPosition(320.f, 380.f);
        muteButton.setFillColor(sf::Color(60, 90, 140));
        muteButton.setOutlineThickness(3.f);
        muteButton.setOutlineColor(sf::Color(100, 150, 220));

        // Seed RNG and build initial menu particle field.
        std::srand(static_cast<unsigned>(std::time(nullptr)));
        initMenuParticles();
    }

    // Clean up heap-allocated objects owned by the game.
    ~Game() {
        delete hammer;
    }

    // Load a new level by setting the number, clearing the chase trail, and rebuilding the layout.
    void loadLevel(int level) {
        currentLevel = level;
        playerTrail.clear();
        buildCommonLevelLayout();
    }

    // Poll and handle window events 
    void handleInput() {
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) window.close();

            if (state == MENU) {
                window.setView(window.getDefaultView());

                if (event.type == sf::Event::MouseButtonPressed) {
                    sf::Vector2i mousePos = sf::Mouse::getPosition(window);
                    sf::Vector2f m(static_cast<float>(mousePos.x), static_cast<float>(mousePos.y));

                    if (menuPage == MAIN_MENU) {
                        if (startButton.getGlobalBounds().contains(m)) {
                            lives = 3;
                            score = 0;
                            diamondsCollected = 0;
                            loadLevel(1);
                            state = PLAYING;
                        }
                        else if (mapButton.getGlobalBounds().contains(m)) {
                            menuPage = MAP_PAGE;
                        }
                        else if (settingsButton.getGlobalBounds().contains(m)) {
                            menuPage = SETTINGS_PAGE;
                        }
                        else if (instructionsButton.getGlobalBounds().contains(m)) {
                            menuPage = INSTRUCTIONS_PAGE;
                        }
                        else if (shopButton.getGlobalBounds().contains(m)) {
                            menuPage = SHOP_PAGE;
                        }
                        else if (exitButton.getGlobalBounds().contains(m)) {
                            window.close();
                        }
                    }
                    else {
                        if (backButton.getGlobalBounds().contains(m)) menuPage = MAIN_MENU;

                        if (menuPage == SETTINGS_PAGE) {
                            if (volDownButton.getGlobalBounds().contains(m)) {
                                musicVolume = std::max(0, musicVolume - 10);
                                musicMuted = (musicVolume == 0);
                            }
                            if (volUpButton.getGlobalBounds().contains(m)) {
                                musicVolume = std::min(100, musicVolume + 10);
                                if (musicVolume > 0) musicMuted = false;
                            }
                            if (muteButton.getGlobalBounds().contains(m)) {
                                musicMuted = !musicMuted;
                            }
                        }
                    }
                }

                if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Enter) {
                    lives = 3;
                    score = 0;
                    diamondsCollected = 0;
                    loadLevel(1);
                    state = PLAYING;
                }
            }
            else if (event.type == sf::Event::KeyPressed) {
                if (event.key.code == sf::Keyboard::Escape) {
                    state = (state == PLAYING) ? PAUSED : (state == PAUSED) ? PLAYING : state;
                }
                if (event.key.code == sf::Keyboard::R && state == PLAYING) {
                    loadLevel(currentLevel);
                }
                if (event.key.code == sf::Keyboard::Enter) {
                    if (state == LEVEL_COMPLETE) {
                        if (currentLevel < 4) { loadLevel(currentLevel + 1); state = PLAYING; }
                        else { state = MENU; menuPage = MAIN_MENU; }
                    }
                    else if (state == GAME_OVER) {
                        state = MENU;
                        menuPage = MAIN_MENU;
                    }
                }
            }
        }
    }

    // Update gameplay (movement, collisions, hazards, pickups, win/lose checks, chaser logic, and camera follow).
    void update() {
        if (state != PLAYING) return;

        // Level 3 uses free-swim movement (no gravity); other levels use platformer physics
        if (currentLevel == 3) {
            player.velocity = { 0.f, 0.f };
            player.grounded = false;

            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Left) || sf::Keyboard::isKeyPressed(sf::Keyboard::A)) player.velocity.x -= player.speed;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Right) || sf::Keyboard::isKeyPressed(sf::Keyboard::D)) player.velocity.x += player.speed;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Space) || sf::Keyboard::isKeyPressed(sf::Keyboard::Up) || sf::Keyboard::isKeyPressed(sf::Keyboard::W)) player.velocity.y -= player.speed;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Down) || sf::Keyboard::isKeyPressed(sf::Keyboard::S)) player.velocity.y += player.speed;

            if (player.velocity.x > 0.f) player.facingDir = 1;
            if (player.velocity.x < 0.f) player.facingDir = -1;

            player.position.x += player.velocity.x;
            player.updatePosition();

            for (auto& platform : platforms) {
                sf::FloatRect pb = player.getBounds();
                sf::FloatRect ob = platform.shape.getGlobalBounds();
                if (pb.intersects(ob)) {
                    if (player.velocity.x > 0) player.position.x = ob.left - pb.width;
                    else if (player.velocity.x < 0) player.position.x = ob.left + ob.width;
                    player.updatePosition();
                }
            }

            float vyBefore = player.velocity.y;
            player.position.y += player.velocity.y;
            player.updatePosition();

            for (auto& platform : platforms) {
                sf::FloatRect pb = player.getBounds();
                sf::FloatRect ob = platform.shape.getGlobalBounds();
                if (pb.intersects(ob)) {
                    if (vyBefore > 0) player.position.y = ob.top - pb.height;
                    else if (vyBefore < 0) player.position.y = ob.top + ob.height;
                    player.velocity.y = 0;
                    player.updatePosition();
                }
            }

            if (player.position.x < 0) player.position.x = 0;
            if (player.position.x + 32.f > WORLD_WIDTH) player.position.x = WORLD_WIDTH - 32.f;

            const float topLimit = 32.f;
            const float bottomLimit = GROUND_Y - 46.f;
            if (player.position.y < topLimit) player.position.y = topLimit;
            if (player.position.y > bottomLimit) player.position.y = bottomLimit;

            player.updatePosition();
        }
        else {
            player.velocity.x = 0.f;

            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Left) || sf::Keyboard::isKeyPressed(sf::Keyboard::A)) player.velocity.x -= player.speed;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Right) || sf::Keyboard::isKeyPressed(sf::Keyboard::D)) player.velocity.x += player.speed;

            if (player.velocity.x > 0.f) player.facingDir = 1;
            if (player.velocity.x < 0.f) player.facingDir = -1;

            if ((sf::Keyboard::isKeyPressed(sf::Keyboard::Space) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::Up) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::W)) && player.grounded) {
                player.velocity.y = player.jumpPower;
                player.grounded = false;
            }

            player.position.x += player.velocity.x;
            player.updatePosition();

            for (auto& platform : platforms) {
                sf::FloatRect pb = player.getBounds();
                sf::FloatRect ob = platform.shape.getGlobalBounds();
                if (pb.intersects(ob)) {
                    if (player.velocity.x > 0) player.position.x = ob.left - pb.width;
                    else if (player.velocity.x < 0) player.position.x = ob.left + ob.width;
                    player.updatePosition();
                }
            }

            player.velocity.y += GRAVITY;
            float vyBefore = player.velocity.y;

            player.position.y += player.velocity.y;
            player.updatePosition();

            player.grounded = false;

            for (auto& platform : platforms) {
                sf::FloatRect pb = player.getBounds();
                sf::FloatRect ob = platform.shape.getGlobalBounds();

                if (pb.intersects(ob)) {
                    if (vyBefore > 0) {
                        player.position.y = ob.top - pb.height;
                        player.velocity.y = 0;
                        player.grounded = true;
                        player.updatePosition();

                        if (platform.breakable) {
                            platform.breakTimer += 1;
                            if (platform.breakTimer > 120) platform.shape.setFillColor(sf::Color(168, 216, 234, 150));
                        }
                    }
                    else if (vyBefore < 0) {
                        player.position.y = ob.top + ob.height;
                        player.velocity.y = 0;
                        player.updatePosition();
                    }
                }
            }

            if (player.position.x < 0) player.position.x = 0;
            if (player.position.x + 32.f > WORLD_WIDTH) player.position.x = WORLD_WIDTH - 32.f;

            bool fellToDeath = false;
            if (currentLevel == 4) { if (player.position.y > WINDOW_HEIGHT) fellToDeath = true; }
            else { if (player.position.y > WINDOW_HEIGHT + 200.f) fellToDeath = true; }

            if (fellToDeath) {
                lives--;
                if (lives <= 0) state = GAME_OVER;
                else loadLevel(currentLevel);
                return;
            }
        }

        // Level 4 chaser: build a player trail, chase the oldest point, respawn if it falls, and damage on contact.
        if (currentLevel == 4 && chaserLoaded) {
            bool input =
                sf::Keyboard::isKeyPressed(sf::Keyboard::Left) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::Right) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::A) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::D) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::W) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::Up) ||
                sf::Keyboard::isKeyPressed(sf::Keyboard::Space);

            if (!chaser.active && input) chaser.active = true;

            if (chaser.active) {
                playerTrail.push_back(player.position);
                const size_t TRAIL_MAX = 90;
                if (playerTrail.size() > TRAIL_MAX) playerTrail.pop_front();
            }

            if (!playerTrail.empty()) {
                sf::Vector2f target = playerTrail.front();
                chaser.updateChase(target, platforms, GRAVITY);

                float dx = chaser.position.x - target.x;
                float dy = chaser.position.y - target.y;
                if ((dx * dx + dy * dy) < (12.f * 12.f)) playerTrail.pop_front();
            }

            if (chaser.position.y > WINDOW_HEIGHT + 200.f) {
                float respawnX = std::max(0.f, player.position.x - 120.f);
                float respawnY = player.position.y;
                chaser.position = { respawnX, respawnY };
                chaser.velocity = { 0.f, 0.f };
                chaser.grounded = false;
                playerTrail.clear();
            }

            if (player.getBounds().intersects(chaser.getBounds())) {
                lives--;
                if (lives <= 0) state = GAME_OVER;
                else loadLevel(currentLevel);
                return;
            }
        }

        // Collect diamonds on intersection and update score
        for (auto& diamond : diamonds) {
            diamond.update();
            if (!diamond.collected && player.getBounds().intersects(diamond.getBounds())) {
                diamond.collected = true;
                diamondsCollected++;
                score += 50;
            }
        }

        // Collect hammer to enable level completion.
        if (hammer && !hammer->collected && player.getBounds().intersects(hammer->getBounds())) {
            hammer->collected = true;
            player.hasHammer = true;
            score += 75;
        }

        // Update enemies and handle player damage on collision.
        for (auto& enemy : enemies) {
            enemy.update();
            if (player.getBounds().intersects(enemy.getBounds())) {
                lives--;
                if (lives <= 0) state = GAME_OVER;
                else loadLevel(currentLevel);
                return;
            }
        }

        // Update icicles and handle damage if hit while falling.
        for (auto& icicle : icicles) {
            icicle.update(player.getBounds());
            if (icicle.falling && player.getBounds().intersects(icicle.getBounds())) {
                lives--;
                if (lives <= 0) state = GAME_OVER;
                else loadLevel(currentLevel);
                return;
            }
        }

        // Trigger level completion once the player has the hammer and reaches the exit.
        if (player.hasHammer && player.getBounds().intersects(exitDoor.getGlobalBounds())) {
            state = LEVEL_COMPLETE;
        }

        // Camera follows player while clamped to world bounds.
        float camX = player.position.x + 16.f;
        camX = std::max(400.f, std::min(camX, WORLD_WIDTH - 400.f));
        view.setCenter(camX, 300.f);
    }

    // Draw the animated menu background, title, and the current menu page (main/map/settings/instructions/shop).
    void drawMenu() {
        window.setView(window.getDefaultView());

        sf::RectangleShape bgGradient(sf::Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
        bgGradient.setFillColor(sf::Color(15, 10, 35));
        window.draw(bgGradient);

        updateMenuAnimation();
        for (auto& p : menuParticles) window.draw(p.shape);
        for (auto& d : floatingDiamonds) window.draw(d.shape);

        if (fontLoaded) {
            sf::Text titleGlow;
            titleGlow.setFont(font);
            titleGlow.setString("OREO ESCAPE");
            titleGlow.setCharacterSize(72);
            titleGlow.setFillColor(sf::Color(255, 215, 0, static_cast<sf::Uint8>(glowPulse)));
            titleGlow.setOutlineThickness(8.f);
            titleGlow.setOutlineColor(sf::Color(255, 150, 0, static_cast<sf::Uint8>(glowPulse * 0.5f)));
            titleGlow.setPosition(175 + titleBounce * 0.5f, 35 + titleBounce);
            window.draw(titleGlow);

            sf::Text title;
            title.setFont(font);
            title.setString("OREO ESCAPE");
            title.setCharacterSize(72);
            title.setFillColor(sf::Color(255, 235, 100));
            title.setOutlineThickness(4.f);
            title.setOutlineColor(sf::Color(180, 100, 0));
            title.setPosition(180, 40 + titleBounce);
            window.draw(title);

            if (menuPage == SETTINGS_PAGE) {
                sf::RectangleShape panel(sf::Vector2f(500, 320));
                panel.setPosition(150, 170);
                panel.setFillColor(sf::Color(15, 10, 35, 240));
                panel.setOutlineThickness(3.f);
                panel.setOutlineColor(sf::Color(255, 215, 0));
                window.draw(panel);

                sf::Text t;
                t.setFont(font);
                t.setString("SETTINGS");
                t.setCharacterSize(24);
                t.setFillColor(sf::Color(255, 215, 0));
                t.setPosition(320, 190);
                window.draw(t);

                sf::Text musicLabel;
                musicLabel.setFont(font);
                musicLabel.setString("Music Volume:");
                musicLabel.setCharacterSize(18);
                musicLabel.setFillColor(sf::Color::White);
                musicLabel.setPosition(200, 260);
                window.draw(musicLabel);

                sf::Text volText;
                volText.setFont(font);
                volText.setCharacterSize(22);
                volText.setFillColor(sf::Color(100, 255, 255));
                volText.setString(std::to_string(musicMuted ? 0 : musicVolume) + "%");
                volText.setPosition(380, 258);
                window.draw(volText);

                sf::RectangleShape volumeBarBg(sf::Vector2f(300.f, 20.f));
                volumeBarBg.setPosition(200.f, 300.f);
                volumeBarBg.setFillColor(sf::Color(60, 60, 80));
                volumeBarBg.setOutlineThickness(2.f);
                volumeBarBg.setOutlineColor(sf::Color(150, 150, 180));
                window.draw(volumeBarBg);

                float barWidth = (musicMuted ? 0 : musicVolume) * 3.0f;
                sf::RectangleShape volumeBarFill(sf::Vector2f(barWidth, 20.f));
                volumeBarFill.setPosition(200.f, 300.f);
                volumeBarFill.setFillColor(sf::Color(50, 255, 100));
                window.draw(volumeBarFill);

                sf::Vector2f m((float)sf::Mouse::getPosition(window).x, (float)sf::Mouse::getPosition(window).y);

                bool downHovered = volDownButton.getGlobalBounds().contains(m);
                volDownButton.setFillColor(downHovered ? sf::Color(100, 150, 255) : sf::Color(70, 110, 200));
                volDownButton.setOutlineColor(downHovered ? sf::Color(180, 200, 255) : sf::Color(120, 160, 255));
                window.draw(volDownButton);

                bool upHovered = volUpButton.getGlobalBounds().contains(m);
                volUpButton.setFillColor(upHovered ? sf::Color(100, 150, 255) : sf::Color(70, 110, 200));
                volUpButton.setOutlineColor(upHovered ? sf::Color(180, 200, 255) : sf::Color(120, 160, 255));
                window.draw(volUpButton);

                bool muteHovered = muteButton.getGlobalBounds().contains(m);
                muteButton.setFillColor(muteHovered ? sf::Color(255, 100, 100) : sf::Color(200, 70, 70));
                muteButton.setOutlineColor(muteHovered ? sf::Color(255, 180, 180) : sf::Color(255, 120, 120));
                window.draw(muteButton);

                sf::Text label;
                label.setFont(font);
                label.setCharacterSize(20);
                label.setFillColor(sf::Color::White);

                label.setString("-");
                label.setPosition(220.f, 383.f);
                window.draw(label);

                label.setString("+");
                label.setPosition(277.f, 383.f);
                window.draw(label);

                label.setCharacterSize(16);
                label.setString(musicMuted ? "UNMUTE" : "MUTE");
                label.setPosition(340.f, 387.f);
                window.draw(label);

                bool backHovered = backButton.getGlobalBounds().contains(m);
                backButton.setFillColor(backHovered ? sf::Color(120, 120, 120) : sf::Color(80, 80, 80));
                backButton.setOutlineThickness(backHovered ? 3.f : 2.f);
                window.draw(backButton);

                sf::Text backText;
                backText.setFont(font);
                backText.setString("BACK");
                backText.setCharacterSize(18);
                backText.setFillColor(sf::Color::White);
                backText.setPosition(backButton.getPosition().x + 30.f, backButton.getPosition().y + 5.f);
                window.draw(backText);

                return;
            }

            sf::Text subtitle;
            subtitle.setFont(font);
            subtitle.setCharacterSize(22);
            subtitle.setFillColor(sf::Color(210, 210, 210));
            subtitle.setPosition(245, 125);
            if (menuPage == MAIN_MENU) subtitle.setString("Cave Adventure Platformer");
            window.draw(subtitle);
        }

        if (menuPage == MAIN_MENU) {
            window.draw(menuPanel);

            sf::Vector2f m((float)sf::Mouse::getPosition(window).x, (float)sf::Mouse::getPosition(window).y);

            auto styleButton = [&](sf::RectangleShape& button, const std::string& label, bool primary, float yPos) {
                bool hovered = button.getGlobalBounds().contains(m);
                button.setPosition(270.f, yPos);

                if (hovered) {
                    button.setOutlineThickness(4.f);
                    if (primary) {
                        button.setFillColor(sf::Color(255, 200, 20));
                        button.setOutlineColor(sf::Color(255, 220, 80));
                    }
                    else {
                        button.setFillColor(sf::Color(70, 110, 180));
                        button.setOutlineColor(sf::Color(150, 190, 255));
                    }
                }
                else {
                    button.setOutlineThickness(3.f);
                    if (primary) {
                        button.setFillColor(sf::Color(255, 180, 0));
                        button.setOutlineColor(sf::Color(200, 140, 0));
                    }
                    else {
                        button.setFillColor(sf::Color(50, 80, 130));
                        button.setOutlineColor(sf::Color(100, 150, 220));
                    }
                }

                window.draw(button);

                if (fontLoaded) {
                    sf::Text t;
                    t.setFont(font);
                    t.setString(label);
                    t.setCharacterSize(primary ? 22 : 20);
                    t.setFillColor(primary ? sf::Color::Black : sf::Color::White);

                    sf::FloatRect tb = t.getLocalBounds();
                    sf::Vector2f bp = button.getPosition();
                    sf::Vector2f bs = button.getSize();
                    t.setPosition(bp.x + (bs.x - tb.width) / 2.f - tb.left,
                        bp.y + (bs.y - tb.height) / 2.f - tb.top - 2.f);
                    window.draw(t);
                }
                };

            styleButton(mapButton, "MAP", false, 175);
            styleButton(settingsButton, "SETTINGS", false, 230);
            styleButton(instructionsButton, "INSTRUCTIONS", false, 285);
            styleButton(shopButton, "SHOP", false, 340);
            styleButton(startButton, "START ADVENTURE", true, 395);
            styleButton(exitButton, "EXIT", false, 450);
        }
        else if (menuPage != SETTINGS_PAGE) {
            sf::RectangleShape panel(sf::Vector2f(500, 320));
            panel.setPosition(150, 170);
            panel.setFillColor(sf::Color(0, 0, 0, 220));
            panel.setOutlineThickness(2.f);
            panel.setOutlineColor(sf::Color(200, 200, 200));
            window.draw(panel);

            sf::Vector2f m((float)sf::Mouse::getPosition(window).x, (float)sf::Mouse::getPosition(window).y);
            bool backHovered = backButton.getGlobalBounds().contains(m);
            backButton.setFillColor(backHovered ? sf::Color(120, 120, 120) : sf::Color(80, 80, 80));
            backButton.setOutlineThickness(backHovered ? 3.f : 2.f);
            window.draw(backButton);

            if (fontLoaded) {
                sf::Text backText;
                backText.setFont(font);
                backText.setString("BACK");
                backText.setCharacterSize(18);
                backText.setFillColor(sf::Color::White);
                backText.setPosition(backButton.getPosition().x + 30.f, backButton.getPosition().y + 5.f);
                window.draw(backText);

                sf::Text content;
                content.setFont(font);
                content.setCharacterSize(14);
                content.setFillColor(sf::Color::White);
                content.setLineSpacing(1.3f);
                content.setPosition(170, 190);

                if (menuPage == INSTRUCTIONS_PAGE) {
                    content.setString(
                        "HOW TO PLAY\n"
                        "--------------------------------------------------------------\n"
                        "Arrow Keys / A, D  : Move left/right\n"
                        "Space / W / Up     : Jump\n"
                        "E                  : Use Hammer on Boulder\n"
                        "ESC                : Pause game\n"
                        "R                  : Restart current level\n\n"
                        "Goal:\n"
                        "- Collect diamonds\n"
                        "- Avoid enemies and hazards\n"
                        "- Break the boulder with your hammer\n"
                        "- Reach the glowing exit door!"
                    );
                }
                else if (menuPage == MAP_PAGE) {
                    content.setString(
                        "MAP OF THE CAVE\n"
                        "--------------------------------------------------------------\n"
                        "Level 1 : Cave Mine\n"
                        "Level 2 : Ice Mine\n"
                        "Level 3 : Underwater Mine\n"
                        "Level 4 : AI Mine\n\n"
                    );
                }
                else if (menuPage == SHOP_PAGE) {
                    struct ShopItemUI { std::string name; std::string desc; int price; };
                    std::vector<ShopItemUI> items = {
                        {"Speed Boost", "Run faster for 10s", 25},
                        {"Extra Life",  "Gain +1 life",       60},
                        {"Shield",      "1 hit protection",   40},
                        {"Oreo Outfit", "Cosmetic skin",      80}
                    };

                    float startX = 185.f, startY = 240.f, cardW = 200.f, cardH = 90.f, gapX = 25.f, gapY = 22.f;

                    for (int i = 0; i < (int)items.size(); i++) {
                        int col = i % 2, row = i / 2;
                        sf::Vector2f pos(startX + col * (cardW + gapX), startY + row * (cardH + gapY));

                        sf::RectangleShape card(sf::Vector2f(cardW, cardH));
                        card.setPosition(pos);
                        card.setFillColor(sf::Color(25, 25, 40, 210));
                        card.setOutlineThickness(2.f);
                        card.setOutlineColor(sf::Color(130, 150, 200, 180));

                        sf::Vector2f mm((float)sf::Mouse::getPosition(window).x, (float)sf::Mouse::getPosition(window).y);
                        bool hovered = card.getGlobalBounds().contains(mm);
                        if (hovered) {
                            card.setFillColor(sf::Color(40, 40, 70, 230));
                            card.setOutlineColor(sf::Color(255, 215, 0, 220));
                            card.setOutlineThickness(3.f);
                        }

                        window.draw(card);

                        sf::Text name;
                        name.setFont(font);
                        name.setCharacterSize(16);
                        name.setFillColor(sf::Color(255, 235, 150));
                        name.setString(items[i].name);
                        name.setPosition(pos.x + 12.f, pos.y + 10.f);
                        window.draw(name);

                        sf::Text desc;
                        desc.setFont(font);
                        desc.setCharacterSize(13);
                        desc.setFillColor(sf::Color(220, 220, 255, 220));
                        desc.setString(items[i].desc);
                        desc.setPosition(pos.x + 12.f, pos.y + 36.f);
                        window.draw(desc);

                        sf::Text price;
                        price.setFont(font);
                        price.setCharacterSize(14);
                        price.setFillColor(sf::Color(150, 255, 200));
                        price.setString("Price: " + std::to_string(items[i].price));
                        price.setPosition(pos.x + 12.f, pos.y + 62.f);
                        window.draw(price);
                    }

                    sf::Text wallet;
                    wallet.setFont(font);
                    wallet.setCharacterSize(16);
                    wallet.setFillColor(sf::Color(200, 255, 255));
                    wallet.setString("Your Diamonds: " + std::to_string(diamondsCollected));
                    wallet.setPosition(185.f, 205.f);
                    window.draw(wallet);
                }

                window.draw(content);
            }
        }
    }

    // Draw the in-game HUD showing level/lives/diamonds/score and whether the hammer is collected.
    void drawHUD() {
        float hudHeight = player.hasHammer ? 170.f : 150.f;

        sf::RectangleShape hudFrame(sf::Vector2f(230.f, hudHeight));
        hudFrame.setPosition(12.f, 12.f);
        hudFrame.setFillColor(sf::Color(25, 15, 25, 230));
        hudFrame.setOutlineThickness(3.f);
        hudFrame.setOutlineColor(sf::Color(255, 215, 120, 230));
        window.draw(hudFrame);

        sf::RectangleShape inner(sf::Vector2f(220.f, hudHeight - 10.f));
        inner.setPosition(17.f, 17.f);
        inner.setFillColor(sf::Color(40, 24, 40, 220));
        window.draw(inner);

        if (fontLoaded) {
            sf::Text title;
            title.setFont(font);
            title.setCharacterSize(16);
            title.setFillColor(sf::Color(255, 215, 0));
            title.setString("CAVE STATUS");
            title.setPosition(25.f, 24.f);
            window.draw(title);

            sf::Text text;
            text.setFont(font);
            text.setCharacterSize(18);
            text.setFillColor(sf::Color(255, 245, 220));
            text.setLineSpacing(1.3f);
            text.setPosition(25.f, 50.f);

            std::stringstream ss;
            ss << "Level: " << currentLevel << " / 4\n";
            ss << "Lives: " << lives << "\n";
            ss << "Diamonds: " << diamondsCollected << "\n";
            ss << "Score: " << score;
            if (player.hasHammer) ss << "\nHammer: READY";

            text.setString(ss.str());
            window.draw(text);
        }
    }

    // Draw the pause overlay and instructions.
    void drawPauseMenu() {
        sf::RectangleShape overlay(sf::Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
        overlay.setFillColor(sf::Color(0, 0, 0, 200));
        window.draw(overlay);

        if (fontLoaded) {
            sf::Text text;
            text.setFont(font);
            text.setString("PAUSED\n\nESC - Resume\nR - Restart Level");
            text.setCharacterSize(40);
            text.setFillColor(sf::Color::White);
            text.setPosition(280, 220);
            window.draw(text);
        }
    }

    // Draw the game over overlay and summary stats.
    void drawGameOver() {
        sf::RectangleShape overlay(sf::Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
        overlay.setFillColor(sf::Color(0, 0, 0, 200));
        window.draw(overlay);

        if (fontLoaded) {
            sf::Text text;
            text.setFont(font);

            std::stringstream ss;
            ss << "GAME OVER\n\n";
            ss << "Final Score: " << score << "\n";
            ss << "Diamonds: " << diamondsCollected << "\n\n";
            ss << "Press ENTER to Menu";

            text.setString(ss.str());
            text.setCharacterSize(36);
            text.setFillColor(sf::Color::Red);
            text.setPosition(220, 180);
            window.draw(text);
        }
    }

    // Draw the level complete overlay with next-step prompt.
    void drawLevelComplete() {
        sf::RectangleShape overlay(sf::Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
        overlay.setFillColor(sf::Color(0, 0, 0, 200));
        window.draw(overlay);

        if (fontLoaded) {
            sf::Text text;
            text.setFont(font);

            std::stringstream ss;
            ss << "LEVEL COMPLETE!\n\n";
            ss << "Score: " << score << "\n";
            ss << "Diamonds: " << diamondsCollected << "\n\n";
            if (currentLevel < 4) ss << "Press ENTER for\nNext Level";
            else ss << "YOU WIN!\nAll Levels Complete!\n\nPress ENTER for Menu";

            text.setString(ss.str());
            text.setCharacterSize(36);
            text.setFillColor(sf::Color::Yellow);
            text.setPosition(220, 150);
            window.draw(text);
        }
    }

    // Render the current state (menu or gameplay), including background, world, HUD, and overlays.
    void render() {
        if (state == MENU) {
            window.setView(window.getDefaultView());
            window.clear(sf::Color(30, 30, 50));
            drawMenu();
        }
        else {
            window.clear();

            window.setView(window.getDefaultView());
            int bgIndex = currentLevel - 1;

            if (bgIndex >= 0 && bgIndex < 4 && bgLoaded[bgIndex]) window.draw(bgSprites[bgIndex]);
            else {
                sf::RectangleShape bgRect(sf::Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
                bgRect.setFillColor(bgColor);
                window.draw(bgRect);
            }

            window.setView(view);

            if (currentLevel == 4 && chaserLoaded) chaser.draw(window);

            for (auto& lava : lavaPools) window.draw(lava.shape);
            for (auto& platform : platforms) window.draw(platform.shape);
            for (auto& diamond : diamonds) diamond.draw(window);
            if (hammer && !hammer->collected) hammer->draw(window);

            window.draw(exitDoor);

            for (auto& rock : fallingRocks) {
                if (rock.active || rock.resetTimer > 0) window.draw(rock.shape);
            }

            for (auto& icicle : icicles) window.draw(icicle.shape);
            for (auto& enemy : enemies) enemy.draw(window);

            player.draw(window);

            window.setView(window.getDefaultView());
            drawHUD();

            if (state == PAUSED) drawPauseMenu();
            if (state == GAME_OVER) drawGameOver();
            if (state == LEVEL_COMPLETE) drawLevelComplete();
        }

        window.display();
    }

    // Main loop: handle input, update game state, and render every frame.
    void run() {
        while (window.isOpen()) {
            handleInput();
            update();
            render();
        }
    }
};

// Program entry point that creates the game and starts the main loop.
int main() {
    Game game;
    game.run();
    return 0;
}
