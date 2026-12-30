/**
 * @file World.cpp
 * @brief The game's rules; see World.h.
 * @author Rene Weller
 */
#include "World.h"

#include <algorithm>
#include <cmath>

namespace headcount
{

namespace
{

constexpr float FireRate[Ranks]   = { 5.0f, 5.0f, 2.5f, 2.5f };      ///< shots per second
constexpr int   ShotDamage[Ranks] = { 1, 10, 200, 2000 };            ///< every soldier counts five hits a second
constexpr float BlastRadius[Ranks] = { 0.0f, 0.0f, 1.5f, 2.6f };     ///< of a shot of the upper ranks
constexpr float RankScale[Ranks]  = { 1.0f, 1.18f, 1.6f, 2.3f };     ///< how much room a figure takes
constexpr float SquadTopSpeed     = 15.0f;
constexpr float LeftFlow          = 5.2f;    ///< the left gates' speed
constexpr float LeftSpacing       = 2.1f;
constexpr float RightFlow         = 7.0f;    ///< the right gates' speed once their barrier is gone
constexpr float RightSpacing      = 1.7f;
constexpr float TakeReach         = 2.35f;   ///< how near the squad's middle must be to a channel's middle
constexpr float NearZone          = 16.0f;   ///< from here on the crowd runs at the squad, across the kerbs too
constexpr float ContactTime       = 0.28f;   ///< seconds of scuffle until both sides fall
constexpr float BombRadius        = 2.7f;

float clamp( float v, float a, float b )
{
    return std::min( std::max( v, a ), b );
}

/// The crowd's radius for jostling.
float bodyRadius( const EnemyS &e )
{
    return e.m_brute ? 0.72f : 0.22f;
}

/// @return what a charge gate is worth after its hits
int chargeWorth( const GateS &g )
{
    return std::min( 25 * g.m_value, -10 * g.m_value + int( g.m_hits / 12.0f * float( g.m_value ) ) );
}

} // namespace

int World::columnOf( float x )
{
    return std::min( std::max( int( ( x + 0.5f * Cell * Columns ) / Cell ), 0 ), Columns - 1 );
}

int World::rowOf( float s )
{
    return std::min( std::max( int( ( s + 12.0f ) / Cell ), 0 ), Rows - 1 );
}

void World::emit( EventE type, float x, float s, int value, float radius, GateE kind )
{
    if ( m_events.size() > 6000 ) return;   // nobody listens (the checks)
    EventS e;
    e.m_type = type;
    e.m_x = x;
    e.m_s = s;
    e.m_value = value;
    e.m_radius = radius;
    e.m_kind = kind;
    m_events.push_back( e );
}

void World::ranksFor( int count, int out[Ranks] )
{
    for ( int r = 0; r < Ranks; r++ ) out[r] = 0;
    // Written as digits first: rank 0 takes what does not fill a higher one; then the highest rank needed is split
    // back into ten smaller figures as long as there is room, so the squad grows evenly.
    int rest = std::max( count, 0 );
    int top = 0;
    out[0] = rest;
    while ( true )
    {
        int figures = 0;
        for ( int r = 0; r < Ranks; r++ ) figures += out[r];
        if ( figures <= MaxFigures || top >= Ranks - 1 ) break;
        const int merge = std::min( ( figures - MaxFigures + 8 ) / 9, out[top] / 10 );
        out[top] -= 10 * merge;
        out[top + 1] += merge;
        top++;
    }
    out[Ranks - 1] = std::min( out[Ranks - 1], MaxFigures );
}

void World::start( const LevelS &level, const UpgradesS &upgrades, unsigned seed )
{
    m_level = level;
    m_upgrades = upgrades;
    m_rng.seed( seed );
    m_state = StateE::RUNNING;
    m_time = 0.0f;
    m_squadX = m_squadV = 0.0f;
    m_rapid = 0.0f;
    m_strike = 0.35f;
    m_kills = m_total = 0;
    m_hurry = 1.0f;
    m_front = level.m_distance;
    m_figures.clear();
    m_enemies.clear();
    m_enemies.reserve( MaxEnemies );
    m_bosses.clear();
    m_bullets.clear();
    m_left.clear();
    m_right.clear();
    m_bombs.clear();
    m_events.clear();
    m_doors = DoorsS{};
    m_doors.m_present = level.m_doors;

    for ( const SegmentS &g : level.m_column ) m_total += g.m_count + g.m_brutes + ( g.m_boss > 0 ? 1 : 0 );

    m_count = 0;
    m_best = 0;
    setCount( int( std::lround( level.m_start * ( 1.0f + 0.5f * upgrades.m_start ) ) ) + 2 * upgrades.m_start );
    m_events.clear();

    // The column from its front into the haze.
    m_segment = 0;
    m_segmentLeft = -1;   // nothing begun yet
    m_waves = 0;
    m_nextRow = level.m_distance - SpawnEdge;
    feedColumn( 0.0f );

    m_leftIndex = 0;
    feedLeft();
    m_rightIndex = 0;
    m_rightEnd = BarrierAt - 6.0f;
    feedRight();
    buildGrid();
}

void World::setCount( int count )
{
    m_count = std::min( std::max( count, 0 ), 999999 );
    m_best = std::max( m_best, m_count );
    syncFigures( m_squadX, -0.5f );
}

float World::damagePerSecond() const
{
    return float( m_count ) * 5.0f * ( 1.0f + 0.1f * m_upgrades.m_rate ) * ( m_rapid > 0.0f ? 2.0f : 1.0f );
}

void World::step( float dt, const InputS &input )
{
    const int parts = std::max( 1, int( std::ceil( dt * 50.0f - 0.001f ) ) );
    InputS    in = input;
    for ( int i = 0; i < parts; i++ )
    {
        tick( dt / float( parts ), in );
        in.m_strike = false;
    }
}

void World::tick( float dt, const InputS &input )
{
    m_time += dt;
    moveSquad( dt, input );
    if ( m_state == StateE::RUNNING )
    {
        const float before = m_strike;
        m_strike = std::min( 1.0f, m_strike + dt / 30.0f * ( 1.0f + 0.25f * m_upgrades.m_strike ) );
        if ( before < 1.0f && m_strike >= 1.0f ) emit( EventE::STRIKE_READY, m_squadX, 0.0f );
        if ( input.m_strike && m_strike >= 1.0f )
        {
            m_strike = 0.0f;
            emit( EventE::STRIKE, m_squadX, 0.0f );
            for ( int i = 0; i < 7; i++ )
            {
                BombS b;
                b.m_x = ( i % 2 == 0 ? -2.6f : 2.6f ) + random( -0.4f, 0.4f );
                b.m_s = 5.0f + 4.6f * float( i );
                b.m_time = 0.65f + 0.13f * float( i );
                m_bombs.push_back( b );
            }
        }
        m_rapid = std::max( 0.0f, m_rapid - dt );
        fire( dt );
    }
    buildGrid();
    moveDoors( dt );
    moveBullets( dt );
    moveBombs( dt );
    moveCrowd( dt );
    moveBosses( dt );
    if ( m_state == StateE::RUNNING ) moveGates( dt );

    // Who fell leaves the lists; after a defeat the crowd runs past the camera and is gone.
    if ( m_state == StateE::LOST ) std::erase_if( m_enemies, []( const EnemyS &e ) { return e.m_s < -22.0f; } );
    std::erase_if( m_enemies, []( const EnemyS &e ) { return e.m_hp <= 0; } );
    std::erase_if( m_bosses, []( const BossS &b ) { return b.m_hp <= 0; } );
    std::erase_if( m_bullets, []( const BulletS &b ) { return b.m_damage <= 0; } );
    std::erase_if( m_left, []( const GateS &g ) { return g.m_s < -9.0f; } );
    std::erase_if( m_right, []( const GateS &g ) { return g.m_s < -9.0f || ( g.m_maxHp > 0 && g.m_hp <= 0 ); } );

    if ( m_state == StateE::RUNNING && !m_level.m_endless && m_enemies.empty() && m_bosses.empty()
         && m_segment >= m_level.m_column.size() )
    {
        m_state = StateE::WON;
        emit( EventE::WIN, m_squadX, 0.0f, m_count );
    }
}

// ---------------------------------------------------------------------------------------------------------- the squad

void World::moveSquad( float dt, const InputS &input )
{
    float want = clamp( input.m_move, -1.0f, 1.0f ) * SquadTopSpeed;
    if ( input.m_hasTarget ) want = clamp( ( input.m_target - m_squadX ) * 9.0f, -SquadTopSpeed, SquadTopSpeed );
    if ( m_state != StateE::RUNNING ) want = 0.0f;
    m_squadV += ( want - m_squadV ) * ( 1.0f - std::exp( -16.0f * dt ) );
    m_squadX += m_squadV * dt;
    if ( std::fabs( m_squadX ) > SquadReach )
    {
        m_squadX = clamp( m_squadX, -SquadReach, SquadReach );
        m_squadV = 0.0f;
    }

    for ( size_t i = 0; i < m_figures.size(); i++ )
    {
        FigureS    &f = m_figures[i];
        const float tx = m_squadX + m_slotX[i], ts = m_slotS[i];
        // Everybody runs along with the squad and, on top of it, to the own place.
        f.m_vx = 0.86f * m_squadV + clamp( ( tx - f.m_x ) * 9.0f, -13.0f, 13.0f );
        f.m_vs = clamp( ( ts - f.m_s ) * 9.0f, -13.0f, 13.0f );
        f.m_x = clamp( f.m_x + f.m_vx * dt, -WallX + 0.35f, WallX - 0.35f );
        f.m_s += f.m_vs * dt;
        f.m_phase += dt * ( 3.0f + 2.2f * std::sqrt( f.m_vx * f.m_vx + f.m_vs * f.m_vs ) );
        f.m_recoil = std::max( 0.0f, f.m_recoil - dt * 9.0f );
        f.m_pop = std::max( 0.0f, f.m_pop - dt * 3.0f );
    }
}

void World::layOut()
{
    std::stable_sort( m_figures.begin(), m_figures.end(), []( const FigureS &a, const FigureS &b ) { return a.m_rank > b.m_rank; } );
    const size_t n = m_figures.size();
    m_slotX.assign( n, 0.0f );
    m_slotS.assign( n, 0.0f );
    float area = 0.0f;
    for ( const FigureS &f : m_figures ) area += 0.25f * RankScale[f.m_rank] * RankScale[f.m_rank];
    const float width = clamp( std::sqrt( area * 1.45f ), 0.5f, 5.3f );

    m_halfWidth = 0.3f;
    float  s = 0.0f;
    size_t i = 0;
    int    row = 0;
    while ( i < n )
    {
        // As many into this row as fit; the big ones come first, so they stand in front.
        const float gap = 0.5f * RankScale[m_figures[i].m_rank];
        size_t      j = i;
        float       used = 0.0f;
        while ( j < n && ( j == i || used + 0.5f * RankScale[m_figures[j].m_rank] <= width + 0.05f ) )
        {
            used += 0.5f * RankScale[m_figures[j].m_rank];
            j++;
        }
        float x = -0.5f * used + ( row % 2 == 1 && j < n ? 0.12f : 0.0f );
        for ( size_t k = i; k < j; k++ )
        {
            const float w = 0.5f * RankScale[m_figures[k].m_rank];
            m_slotX[k] = x + 0.5f * w;
            m_slotS[k] = s - 0.5f * ( gap - 0.5f );
            m_halfWidth = std::max( m_halfWidth, std::fabs( m_slotX[k] ) + 0.5f * w );
            x += w;
        }
        s -= 0.94f * gap;
        i = j;
        row++;
    }
    m_depth = std::max( 0.3f, -s );
}

void World::syncFigures( float x, float s )
{
    int want[Ranks], have[Ranks] = {};
    ranksFor( m_count, want );
    for ( const FigureS &f : m_figures ) have[f.m_rank]++;

    // Promotions and demotions happen in place: a figure of a rank with too many takes the place that is missing.
    for ( int up = Ranks - 1; up >= 0; up-- )
    {
        for ( int step = 1; step < Ranks && have[up] < want[up]; step++ )
        {
            for ( int from : { up - step, up + step } )
            {
                if ( from < 0 || from >= Ranks ) continue;
                for ( FigureS &f : m_figures )
                {
                    if ( have[up] >= want[up] || have[from] <= want[from] ) break;
                    if ( f.m_rank != from ) continue;
                    f.m_rank = up;
                    f.m_pop = 1.0f;
                    have[from]--;
                    have[up]++;
                    if ( up > from ) emit( EventE::PROMOTE, f.m_x, f.m_s, up );
                }
            }
        }
    }
    // Too many: the ones nearest to the place of the loss go.
    for ( int r = 0; r < Ranks; r++ )
    {
        while ( have[r] > want[r] )
        {
            size_t at = m_figures.size();
            float  best = 1e9f;
            for ( size_t i = 0; i < m_figures.size(); i++ )
            {
                if ( m_figures[i].m_rank != r ) continue;
                const float dx = m_figures[i].m_x - x, ds = m_figures[i].m_s - s;
                if ( dx * dx + ds * ds < best )
                {
                    best = dx * dx + ds * ds;
                    at = i;
                }
            }
            if ( at >= m_figures.size() ) break;
            m_figures.erase( m_figures.begin() + ptrdiff_t( at ) );
            have[r]--;
        }
        while ( have[r] < want[r] )
        {
            FigureS f;
            f.m_rank = r;
            f.m_x = x + random( -0.9f, 0.9f );
            f.m_s = s + random( -0.6f, 0.6f );
            f.m_pop = 1.0f;
            f.m_phase = random( 0.0f, 6.28f );
            f.m_cool = random( 0.0f, 1.0f / FireRate[r] );
            m_figures.push_back( f );
            have[r]++;
        }
    }
    layOut();
}

void World::fire( float dt )
{
    if ( m_enemies.empty() && m_bosses.empty() ) return;
    const float rate = ( 1.0f + 0.1f * m_upgrades.m_rate ) * ( m_rapid > 0.0f ? 2.0f : 1.0f );
    for ( FigureS &f : m_figures )
    {
        f.m_cool -= dt * rate;
        if ( f.m_cool > 0.0f ) continue;
        f.m_cool += 1.0f / FireRate[f.m_rank];
        if ( f.m_cool <= 0.0f ) f.m_cool = random( 0.0f, 1.0f / FireRate[f.m_rank] );
        f.m_recoil = 1.0f;
        BulletS b;
        b.m_rank = f.m_rank;
        b.m_x = f.m_x + 0.1f * RankScale[f.m_rank];
        b.m_s = b.m_from = f.m_s + 0.45f * RankScale[f.m_rank];
        b.m_y = 0.52f * RankScale[f.m_rank];
        b.m_vx = random( -1.5f, 1.5f );
        b.m_damage = ShotDamage[f.m_rank];
        if ( f.m_rank == 0 )
        {
            if ( random() < 0.2f * float( m_upgrades.m_pierce ) ) b.m_damage++;
        }
        else
        {
            b.m_damage += b.m_damage * m_upgrades.m_pierce / 5;
        }
        m_bullets.push_back( b );
        emit( EventE::SHOT, b.m_x, b.m_s, f.m_rank );
    }
}

void World::lose( int soldiers, float x, float s )
{
    if ( soldiers <= 0 || m_state != StateE::RUNNING ) return;
    const int gone = std::min( soldiers, m_count );
    m_count -= gone;
    emit( EventE::LOSS, x, s, gone );
    syncFigures( x, s );
    if ( m_count <= 0 )
    {
        m_state = StateE::LOST;
        emit( EventE::LOSE, x, s );
    }
}

// --------------------------------------------------------------------------------------------------- hits and blasts

bool World::damage( EnemyS &e, int amount )
{
    e.m_hp -= amount;
    if ( e.m_hp > 0 )
    {
        e.m_flash = 1.0f;
        emit( EventE::HIT, e.m_x, e.m_s, e.m_tier );
        return false;
    }
    m_kills++;
    emit( EventE::KILL, e.m_x, e.m_s, e.m_tier + ( e.m_brute ? 8 : 0 ) );
    return true;
}

bool World::damageBoss( BossS &b, int amount )
{
    if ( b.m_hp <= 0 ) return false;
    b.m_hp -= amount;
    b.m_flash = 1.0f;
    if ( b.m_hp > 0 )
    {
        emit( EventE::BOSS_HIT, b.m_x, b.m_s, amount );
        return false;
    }
    m_kills++;
    emit( EventE::BOSS_DEAD, b.m_x, b.m_s );
    return true;
}

void World::damageBarrier( GateS &g, int amount, float x )
{
    if ( g.m_hp <= 0 ) return;
    g.m_hp -= int( std::ceil( float( amount ) * ( 1.0f + 0.25f * float( m_upgrades.m_crowbar ) ) - 0.001f ) );
    g.m_shake = 1.0f;
    if ( g.m_hp > 0 )
    {
        emit( EventE::BARRIER_HIT, x, g.m_s );
        return;
    }
    g.m_hp = 0;
    g.m_done = true;
    emit( EventE::BARRIER_BREAK, ChannelX, g.m_s, g.m_maxHp );
}

void World::explode( float x, float s, float radius, int pool, int perHead )
{
    emit( EventE::EXPLOSION, x, s, 0, radius );
    const int c0 = columnOf( x - radius - 0.6f ), c1 = columnOf( x + radius + 0.6f );
    const int r0 = rowOf( s - radius - 0.6f ), r1 = rowOf( s + radius + 0.6f );
    for ( int r = r0; r <= r1 && pool > 0; r++ )
    {
        for ( int i = m_cellStart[size_t( r * Columns + c0 )]; i < m_cellStart[size_t( r * Columns + c1 + 1 )] && pool > 0; i++ )
        {
            EnemyS &e = m_enemies[size_t( m_order[size_t( i )] )];
            if ( e.m_hp <= 0 ) continue;
            const float dx = e.m_x - x, ds = e.m_s - s, reach = radius + 0.5f * bodyRadius( e );
            if ( dx * dx + ds * ds > reach * reach ) continue;
            const int d = std::min( { e.m_hp, pool, perHead } );
            damage( e, d );
            pool -= d;
        }
    }
}

void World::moveBullets( float dt )
{
    GateS *barrier = nullptr;
    for ( GateS &g : m_right )
    {
        if ( g.m_hp > 0 )
        {
            barrier = &g;
            break;
        }
    }

    for ( BulletS &b : m_bullets )
    {
        const float way = BulletSpeed * dt;
        const int   parts = std::max( 1, int( std::ceil( way / 0.42f ) ) );
        for ( int p = 0; p < parts && b.m_damage > 0; p++ )
        {
            const float s0 = b.m_s;
            b.m_s += way / float( parts );
            b.m_x += b.m_vx * dt / float( parts );
            if ( b.m_s - b.m_from > BulletRange || std::fabs( b.m_x ) > WallX )
            {
                b.m_damage = 0;
                break;
            }
            // Steel: the barrier on the right and a shut door in the middle.
            if ( barrier && barrier->m_hp > 0 && s0 <= barrier->m_s && b.m_s > barrier->m_s - 0.3f
                 && b.m_x > ChannelX - ChannelHalf - 0.15f )
            {
                damageBarrier( *barrier, b.m_damage, b.m_x );
                if ( b.m_rank >= 2 ) emit( EventE::EXPLOSION, b.m_x, barrier->m_s - 0.4f, 0, 0.7f * BlastRadius[b.m_rank] );
                b.m_damage = 0;
                break;
            }
            if ( m_doors.m_present && s0 <= DoorAt && b.m_s > DoorAt && std::fabs( b.m_x ) < LaneHalf
                 && ( b.m_x < 0.0f ? m_doors.m_left : m_doors.m_right ) > 0.5f )
            {
                emit( EventE::BARRIER_HIT, b.m_x, DoorAt );
                b.m_damage = 0;
                break;
            }
            // A charge gate counts the hits.
            if ( b.m_x < -ChannelX + ChannelHalf )
            {
                for ( GateS &g : m_left )
                {
                    if ( g.m_kind != GateE::CHARGE || g.m_done || s0 > g.m_s || b.m_s < g.m_s ) continue;
                    g.m_hits += float( b.m_damage );
                    g.m_shake = 1.0f;
                    emit( EventE::HIT, b.m_x, g.m_s, 0 );
                    b.m_damage = 0;
                    break;
                }
                if ( b.m_damage <= 0 ) break;
            }
            for ( BossS &o : m_bosses )
            {
                const float dx = o.m_x - b.m_x, ds = o.m_s - b.m_s;
                if ( o.m_hp <= 0 || dx * dx + ds * ds > o.m_radius * o.m_radius ) continue;
                damageBoss( o, b.m_damage );
                if ( b.m_rank >= 2 ) emit( EventE::EXPLOSION, b.m_x, b.m_s, 0, 0.7f * BlastRadius[b.m_rank] );
                b.m_damage = 0;
                break;
            }
            if ( b.m_damage <= 0 ) break;
            // The crowd: the nearest of those the bullet touches in this piece of its way.
            const int c0 = columnOf( b.m_x - 0.9f ), c1 = columnOf( b.m_x + 0.9f );
            const int r0 = rowOf( b.m_s - 0.9f ), r1 = rowOf( b.m_s + 0.9f );
            for ( int r = r0; r <= r1 && b.m_damage > 0; r++ )
            {
                for ( int i = m_cellStart[size_t( r * Columns + c0 )]; i < m_cellStart[size_t( r * Columns + c1 + 1 )]; i++ )
                {
                    EnemyS &e = m_enemies[size_t( m_order[size_t( i )] )];
                    if ( e.m_hp <= 0 ) continue;
                    const float dx = e.m_x - b.m_x, ds = e.m_s - b.m_s;
                    const float reach = bodyRadius( e ) + ( b.m_rank == 0 ? 0.12f : 0.2f );
                    if ( dx * dx + ds * ds > reach * reach ) continue;
                    if ( b.m_rank >= 2 )
                    {
                        explode( b.m_x, b.m_s, BlastRadius[b.m_rank], b.m_damage, b.m_damage );
                        b.m_damage = 0;
                        break;
                    }
                    const int d = std::min( e.m_hp, b.m_damage );
                    damage( e, d );
                    b.m_damage -= d;
                    if ( b.m_damage <= 0 ) break;
                }
            }
        }
    }
}

void World::moveBombs( float dt )
{
    for ( BombS &b : m_bombs )
    {
        b.m_time -= dt;
        if ( b.m_time > 0.0f ) continue;
        const int perHead = 4 + int( float( m_count ) * 0.1f );
        explode( b.m_x, b.m_s, BombRadius, 1 << 28, perHead );
        for ( BossS &o : m_bosses )
        {
            const float dx = o.m_x - b.m_x, ds = o.m_s - b.m_s, reach = o.m_radius + BombRadius;
            if ( dx * dx + ds * ds < reach * reach ) damageBoss( o, 20 + 4 * m_count );
        }
    }
    std::erase_if( m_bombs, []( const BombS &b ) { return b.m_time <= 0.0f; } );
}

// ---------------------------------------------------------------------------------------------------------- the crowd

void World::feedColumn( float metres )
{
    m_nextRow -= metres;
    while ( m_nextRow <= 0.0f )
    {
        if ( m_segmentLeft <= 0 )
        {
            if ( m_segmentLeft == 0 ) m_segment++;   // the last one is through
            if ( m_level.m_endless && m_segment >= m_level.m_column.size() )
            {
                m_level.m_column.push_back( endlessSegment( int( m_segment ) ) );
            }
            if ( m_segment >= m_level.m_column.size() ) return;
            const SegmentS &g = m_level.m_column[m_segment];
            m_segmentLeft = g.m_count;
            m_bruteEvery = g.m_brutes > 0 ? std::max( 1, g.m_count / g.m_brutes ) : 0;
            m_bruteCount = m_bruteEvery / 2;
            m_waves++;
            // Mean hit points between two tiers: a mix of both.
            const float hp = std::max( 1.0f, g.m_hp * m_level.m_hard );
            m_tier = 0;
            while ( m_tier < Tiers - 1 && float( TierHp[m_tier + 1] ) <= hp ) m_tier++;
            m_elite = m_tier == Tiers - 1 ? 0.0f : ( hp - float( TierHp[m_tier] ) ) / float( TierHp[m_tier + 1] - TierHp[m_tier] );
            m_nextRow += g.m_gap;
            if ( g.m_boss > 0 )
            {
                BossS b;
                b.m_hp = b.m_maxHp = std::max( 1, int( float( g.m_boss ) * m_level.m_hard ) );
                b.m_s = SpawnEdge + m_nextRow + 5.0f;
                b.m_x = random( -1.5f, 1.5f );
                m_bosses.push_back( b );
            }
            continue;
        }
        if ( m_enemies.size() + 64 > size_t( MaxEnemies ) )
        {
            m_nextRow = 0.4f;
            return;
        }
        const SegmentS &g = m_level.m_column[m_segment];
        const float     s = SpawnEdge + m_nextRow;
        const float     half = LaneHalf - 0.35f;
        const int       row = std::max( 1, int( 2.0f * half / g.m_spacing ) );
        const float     shift = random( -0.25f, 0.25f ) * g.m_spacing;
        for ( int i = 0; i < row && m_segmentLeft > 0; i++ )
        {
            EnemyS e;
            e.m_x = clamp( -half + ( float( i ) + 0.5f ) * 2.0f * half / float( row ) + shift + random( -0.1f, 0.1f ) * g.m_spacing, -half, half );
            e.m_s = s + random( -0.2f, 0.2f ) * g.m_spacing;
            e.m_phase = random( 0.0f, 6.28f );
            e.m_pace = random( 0.93f, 1.09f );
            e.m_tier = uint8_t( m_tier + ( random() < m_elite ? 1 : 0 ) );
            e.m_hp = TierHp[e.m_tier];
            m_enemies.push_back( e );
            m_segmentLeft--;
            if ( m_bruteEvery > 0 && ++m_bruteCount >= m_bruteEvery )
            {
                m_bruteCount = 0;
                EnemyS b = e;
                b.m_brute = 1;
                b.m_tier = uint8_t( m_tier );
                b.m_hp = 25 * TierHp[b.m_tier];
                b.m_x = random( -half + 0.6f, half - 0.6f );
                m_enemies.push_back( b );
            }
        }
        m_nextRow += 0.9f * g.m_spacing;
    }
}

void World::buildGrid()
{
    const size_t cells = size_t( Columns * Rows );
    m_cellStart.assign( cells + 1, 0 );
    m_cellOf.resize( m_enemies.size() );
    for ( size_t i = 0; i < m_enemies.size(); i++ )
    {
        const EnemyS &e = m_enemies[i];
        if ( e.m_s >= GridEdge - 0.01f )
        {
            m_cellOf[i] = -1;
            continue;
        }
        m_cellOf[i] = rowOf( e.m_s ) * Columns + columnOf( e.m_x );
        m_cellStart[size_t( m_cellOf[i] ) + 1]++;
    }
    for ( size_t c = 0; c < cells; c++ ) m_cellStart[c + 1] += m_cellStart[c];
    m_order.resize( size_t( m_cellStart[cells] ) );
    static thread_local std::vector<int> at;
    at.assign( m_cellStart.begin(), m_cellStart.end() - 1 );
    for ( size_t i = 0; i < m_enemies.size(); i++ )
    {
        if ( m_cellOf[i] >= 0 ) m_order[size_t( at[size_t( m_cellOf[i] )]++ )] = int( i );
    }
}

void World::moveCrowd( float dt )
{
    // The front: where a handful has arrived.
    const int inGrid = m_cellStart[size_t( Columns * Rows )];
    m_front = SpawnEdge;
    if ( inGrid > 0 )
    {
        const int few = std::min( inGrid, 6 );
        for ( int r = 0; r < Rows; r++ )
        {
            if ( m_cellStart[size_t( ( r + 1 ) * Columns )] >= few )
            {
                m_front = float( r ) * Cell - 12.0f;
                break;
            }
        }
    }
    else
    {
        for ( const EnemyS &e : m_enemies ) m_front = std::min( m_front, e.m_s );
    }
    for ( const BossS &b : m_bosses ) m_front = std::min( m_front, b.m_s );

    // While its front is far away the column hurries, so a strong squad never waits; a jam before the doors holds it.
    const float ramp = clamp( ( m_time - 12.0f ) / 8.0f, 0.0f, 1.0f );
    float       hurry = 1.0f + 2.4f * ramp * clamp( ( m_front - 26.0f ) / 30.0f, 0.0f, 1.0f );
    if ( m_doors.m_present )
    {
        const int   r0 = rowOf( 82.0f ), r1 = rowOf( 97.0f );
        const float dense = float( m_cellStart[size_t( r1 * Columns )] - m_cellStart[size_t( r0 * Columns )] ) / ( 15.0f * 2.0f * LaneHalf );
        hurry *= clamp( 1.0f - ( dense - 5.5f ) / 3.0f, 0.05f, 1.0f );
    }
    m_hurry += ( hurry - m_hurry ) * ( 1.0f - std::exp( -1.6f * dt ) );
    const float v = m_state == StateE::WON ? 0.0f : m_level.m_speed * m_hurry;
    feedColumn( v * dt );

    int   lost = 0;
    float lostX = m_squadX, lostS = 0.0f;
    for ( size_t i = 0; i < m_enemies.size(); i++ )
    {
        EnemyS &e = m_enemies[i];
        if ( e.m_hp <= 0 ) continue;
        e.m_flash = std::max( 0.0f, e.m_flash - 7.0f * dt );
        if ( m_cellOf.size() <= i || m_cellOf[i] < 0 )
        {
            e.m_s -= v * dt;
            e.m_phase += v * dt * 4.2f;
            continue;
        }
        const float pace = e.m_s < 60.0f ? e.m_pace : 1.0f;
        float       dirX = 0.0f, dirS = -1.0f;
        const bool  near = e.m_s < NearZone;
        if ( near && m_state == StateE::RUNNING )
        {
            const float t = clamp( ( NearZone - e.m_s ) / 9.0f, 0.0f, 1.0f );
            const float tx = clamp( e.m_x, m_squadX - m_halfWidth, m_squadX + m_halfWidth ) - e.m_x;
            const float ts = -0.4f * m_depth - e.m_s;
            const float len = std::max( 0.01f, std::sqrt( tx * tx + ts * ts ) );
            dirX = t * tx / len;
            dirS = -1.0f + t * ( ts / len + 1.0f );
        }
        if ( m_doors.m_present && e.m_s > DoorAt && e.m_s < DoorAt + 16.0f )
        {
            const float hold = 1.6f * clamp( ( DoorAt + 16.0f - e.m_s ) / 12.0f, 0.0f, 1.0f );
            if ( m_doors.m_left > 0.4f && e.m_x < 0.7f ) dirX += hold;
            if ( m_doors.m_right > 0.4f && e.m_x > -0.7f ) dirX -= hold;
        }

        // Jostling: away from everybody nearer than two radii, slower behind somebody's back.
        float       pushX = 0.0f, pushS = 0.0f, slow = 1.0f;
        const float ri = bodyRadius( e );
        const int   span = e.m_brute ? 2 : 1;
        const int   cc = m_cellOf[i] % Columns, cr = m_cellOf[i] / Columns;
        for ( int r = std::max( 0, cr - span ); r <= std::min( Rows - 1, cr + span ); r++ )
        {
            const int a = m_cellStart[size_t( r * Columns + std::max( 0, cc - span ) )];
            const int b = m_cellStart[size_t( r * Columns + std::min( Columns - 1, cc + span ) + 1 )];
            for ( int k = a; k < b; k++ )
            {
                const EnemyS &o = m_enemies[size_t( m_order[size_t( k )] )];
                if ( &o == &e || o.m_hp <= 0 ) continue;
                const float dx = e.m_x - o.m_x, ds = e.m_s - o.m_s;
                const float reach = ri + bodyRadius( o );
                const float d2 = dx * dx + ds * ds;
                if ( d2 >= reach * reach ) continue;
                const float d = std::sqrt( d2 ) + 0.001f;
                const float w = ( reach - d ) / d * ( e.m_brute ? 0.08f : o.m_brute ? 0.9f : 0.5f );
                pushX += dx * w;
                pushS += ds * w;
                if ( ds > 0.6f * d ) slow = std::max( 0.25f, slow - 0.22f );
            }
        }
        for ( const BossS &o : m_bosses )
        {
            const float dx = e.m_x - o.m_x, ds = e.m_s - o.m_s;
            const float reach = o.m_radius * 0.8f + ri;
            const float d2 = dx * dx + ds * ds;
            if ( d2 >= reach * reach ) continue;
            const float d = std::sqrt( d2 ) + 0.001f;
            pushX += dx / d * ( reach - d ) * 0.6f;
            pushS += ds / d * ( reach - d ) * 0.6f;
        }

        // The squad: who touches a figure stops and scuffles; then both fall, hit point against soldier.
        bool touching = false;
        if ( m_state == StateE::RUNNING && e.m_s < 1.6f && std::fabs( e.m_x - m_squadX ) < m_halfWidth + 1.4f )
        {
            for ( const FigureS &f : m_figures )
            {
                const float dx = e.m_x - f.m_x, ds = e.m_s - f.m_s;
                const float reach = ri + 0.26f * RankScale[f.m_rank] + 0.08f;
                if ( dx * dx + ds * ds < reach * reach )
                {
                    touching = true;
                    break;
                }
            }
        }
        if ( touching )
        {
            e.m_fight += dt;
            if ( e.m_fight >= ContactTime )
            {
                e.m_fight = 0.0f;
                const int d = std::min( e.m_hp, e.m_brute ? 4 * TierHp[e.m_tier] : TierHp[e.m_tier] );
                lost += d;
                lostX = e.m_x;
                lostS = e.m_s;
                damage( e, d );
                if ( e.m_hp <= 0 ) continue;
            }
        }
        const float go = touching ? 0.0f : ( near ? 1.25f : 1.0f ) * pace * slow * v;
        const float old = e.m_x;
        const float maxPush = 3.2f * dt;
        e.m_x += dirX * go * dt + clamp( pushX * 0.45f, -maxPush, maxPush );
        float s = e.m_s + dirS * go * dt + clamp( pushS * 0.45f, -maxPush, maxPush );
        if ( m_doors.m_present && e.m_s >= DoorAt + 0.3f && s < DoorAt + 0.35f
             && ( e.m_x < 0.0f ? m_doors.m_left : m_doors.m_right ) > 0.4f )
        {
            s = DoorAt + 0.35f;
        }
        e.m_s = m_state == StateE::RUNNING ? std::max( s, -11.0f ) : s;
        const float side = e.m_s > NearZone - 1.0f ? LaneHalf - 0.3f : WallX - 0.35f;
        e.m_x = clamp( e.m_x, -side, side );
        e.m_vx += ( ( e.m_x - old ) / std::max( dt, 0.001f ) - e.m_vx ) * std::min( 1.0f, 6.0f * dt );
        e.m_phase += dt * ( 1.5f + go * 4.0f );
    }
    if ( lost > 0 ) lose( lost, lostX, lostS );
}

void World::moveBosses( float dt )
{
    const float v = m_state == StateE::WON ? 0.0f : m_level.m_speed * m_hurry;
    int         lost = 0;
    float       at = 0.0f, atS = 0.0f;
    for ( BossS &b : m_bosses )
    {
        if ( b.m_hp <= 0 ) continue;
        b.m_flash = std::max( 0.0f, b.m_flash - 6.0f * dt );
        b.m_stomp = std::max( 0.0f, b.m_stomp - 2.2f * dt );
        const float ax = clamp( b.m_x, m_squadX - m_halfWidth, m_squadX + m_halfWidth ), as = clamp( b.m_s, -m_depth, 0.3f );
        const float dx = ax - b.m_x, ds = as - b.m_s, d = std::sqrt( dx * dx + ds * ds );
        if ( m_state == StateE::RUNNING && d < b.m_radius + 0.7f )
        {
            b.m_stompCool -= dt;
            if ( b.m_stompCool <= 0.0f )
            {
                b.m_stompCool = 1.15f;
                b.m_stomp = 1.0f;
                lost += std::max( 6, m_count * 15 / 100 );
                at = ax;
                atS = as;
                emit( EventE::BOSS_STOMP, ax, as );
            }
            continue;
        }
        b.m_stompCool = std::max( 0.45f, b.m_stompCool - dt );
        float dirX = 0.0f, dirS = -1.0f;
        if ( b.m_s < NearZone && d > 0.01f )
        {
            dirX = dx / d;
            dirS = ds / d;
        }
        const float go = b.m_s < GridEdge ? 0.9f * v : v;
        b.m_x += dirX * go * dt;
        b.m_s += dirS * go * dt;
        if ( m_doors.m_present && b.m_s > DoorAt && b.m_s < DoorAt + 14.0f ) b.m_x += ( 0.0f - b.m_x ) * dt;
        if ( b.m_s > NearZone ) b.m_x = clamp( b.m_x, -LaneHalf + b.m_radius, LaneHalf - b.m_radius );
        b.m_phase += dt * ( 0.6f + go * 1.1f );
    }
    if ( lost > 0 ) lose( lost, at, atS );
}

// ------------------------------------------------------------------------------------------------- gates and barriers

void World::feedLeft()
{
    float end = 24.0f - LeftSpacing;
    if ( !m_left.empty() ) end = m_left.back().m_s;
    const std::string &pattern = m_level.m_left;
    if ( pattern.empty() ) return;
    while ( end < SpawnEdge )
    {
        end += LeftSpacing;
        GateS g;
        g.m_s = end;
        g.m_value = m_level.m_leftValue + int( m_level.m_leftRamp * float( m_leftIndex ) / 10.0f );
        switch ( pattern[m_leftIndex % pattern.size()] )
        {
        case '-':
            g.m_kind = GateE::MINUS;
            g.m_value *= 5;
            break;
        case 'x':
            g.m_kind = GateE::TIMES;
            g.m_value = 2;
            break;
        case 'r': g.m_kind = GateE::RAPID; break;
        case 'c': g.m_kind = GateE::CHARGE; break;
        case '.': g.m_done = true; break;   // a gap: a gate nobody sees
        default: g.m_kind = GateE::PLUS; break;
        }
        if ( g.m_done ) g.m_value = 0;
        m_left.push_back( g );
        m_leftIndex++;
    }
}

void World::feedRight()
{
    while ( m_rightEnd < SpawnEdge )
    {
        if ( m_level.m_endless && m_rightIndex >= m_level.m_right.size() )
        {
            m_level.m_right.push_back( endlessBarrier( int( m_rightIndex ) ) );
        }
        if ( m_rightIndex >= m_level.m_right.size() ) return;
        const BarrierS &b = m_level.m_right[m_rightIndex++];
        GateS           g;
        m_rightEnd += 6.0f;
        g.m_s = m_rightEnd;
        g.m_hp = g.m_maxHp = b.m_hp;
        g.m_kind = b.m_kind;
        m_right.push_back( g );
        m_rightEnd += 0.6f;
        for ( int i = 0; i < b.m_gates; i++ )
        {
            m_rightEnd += RightSpacing;
            GateS o;
            o.m_s = m_rightEnd;
            o.m_kind = b.m_kind;
            o.m_value = b.m_value;
            m_right.push_back( o );
        }
    }
}

void World::takeGate( GateS &g, float x )
{
    g.m_done = true;
    int change = 0;
    switch ( g.m_kind )
    {
    case GateE::PLUS: change = g.m_value; break;
    case GateE::TIMES: change = m_count * ( g.m_value - 1 ); break;
    case GateE::MINUS: change = -std::min( g.m_value, m_count - 1 ); break;
    case GateE::RAPID: m_rapid = std::min( 14.0f, m_rapid + 7.0f ); break;
    case GateE::CHARGE: change = std::max( chargeWorth( g ), 1 - m_count ); break;
    }
    g.m_value = change;
    if ( change != 0 )
    {
        m_count = std::min( m_count + change, 999999 );
        m_best = std::max( m_best, m_count );
        syncFigures( x, 0.3f );
    }
    emit( EventE::GATE, x, 0.3f, change, 0.0f, g.m_kind );
}

void World::moveGates( float dt )
{
    for ( GateS &g : m_left )
    {
        g.m_s -= LeftFlow * dt;
        g.m_shake = std::max( 0.0f, g.m_shake - 8.0f * dt );
        if ( !g.m_done && g.m_s < 0.3f && g.m_s > -0.8f && std::fabs( m_squadX + ChannelX ) < TakeReach ) takeGate( g, -ChannelX );
    }
    feedLeft();

    // On the right everything behind the front barrier waits; what lies before it runs to the squad.
    float flow = RightFlow * dt;
    bool  free = true;
    for ( GateS &g : m_right )
    {
        g.m_shake = std::max( 0.0f, g.m_shake - 8.0f * dt );
        if ( free && g.m_hp > 0 )
        {
            free = false;
            flow = std::min( flow, std::max( 0.0f, g.m_s - BarrierAt ) );
        }
        g.m_s -= flow;
        if ( free && !g.m_done && g.m_maxHp == 0 && g.m_s < 0.3f && g.m_s > -0.8f && std::fabs( m_squadX - ChannelX ) < TakeReach )
        {
            takeGate( g, ChannelX );
        }
    }
    m_rightEnd -= flow;
    feedRight();
}

void World::moveDoors( float dt )
{
    if ( !m_doors.m_present ) return;
    const float before = m_doors.m_time;
    m_doors.m_time = std::fmod( m_doors.m_time + dt, 10.0f );
    const float t = m_doors.m_time;
    const float left = t < 4.0f ? 1.0f : 0.0f, right = t >= 5.0f && t < 9.0f ? 1.0f : 0.0f;
    m_doors.m_left += clamp( left - m_doors.m_left, -2.5f * dt, 2.5f * dt );
    m_doors.m_right += clamp( right - m_doors.m_right, -2.5f * dt, 2.5f * dt );
    for ( float edge : { 4.0f, 5.0f, 9.0f } )
    {
        if ( before < edge && t >= edge ) emit( EventE::DOOR, edge < 4.5f ? -2.7f : 2.7f, DoorAt );
    }
    if ( t < before ) emit( EventE::DOOR, -2.7f, DoorAt );
}

} // namespace headcount
