#include "include/snake.h"

Snake::Snake()
{
    body.reserve(300);
    // Reset();
}

Snake::~Snake() {
}

void Snake::Reset(Room& room) {
    // setting snake init move direction by checking entrance position
    GridPosition spawn_pos = room.GetEntrance();
    DoorSide door_side = room.GetDoorSide(spawn_pos);
    if (door_side == DoorSide::LEFT) { 
        snake_move = dir_right;
        queued_direction = dir_right;
        spawn_pos.x += 1;
    } else if (door_side == DoorSide::RIGHT) { 
        snake_move = dir_left;
        queued_direction = dir_left;
        spawn_pos.x -= 1;
    } else if (door_side == DoorSide::UP) { 
        snake_move = dir_down;
        queued_direction = dir_down;
        spawn_pos.y += 1;
    } else if (door_side == DoorSide::DOWN) { 
        snake_move = dir_up;
        queued_direction = dir_up;
        spawn_pos.y -= 1;
    }
    has_queued_direction = false;
    movement_elapsed = 0.0f;
    animation_elapsed = 0.0f;

    frame_counter = 0;
    flip_frame = 1;

    body.clear();

    unfold_steps = 0;
    
    const std::size_t starting_length = 1 + std::min(max_followers,
        static_cast<std::size_t>(init_length - 1));
    for (std::size_t i = 0; i < starting_length; ++i) {
        Soldier soldier(SoldierType::Basic);
        soldier.position = spawn_pos;
        soldier.cur_dir = snake_move;
        soldier.pre_dir = snake_move;
        soldier.has_joined_squad = true;
        body.push_back(soldier);
    }
}

void Snake::EnterRoom(Room& room) {
    // setting snake init move direction by checking entrance position
    GridPosition spawn_pos = room.GetEntrance();
    DoorSide door_side = room.GetDoorSide(spawn_pos);
    if (door_side == DoorSide::LEFT) { 
        snake_move = dir_right;
        queued_direction = dir_right;
        spawn_pos.x += 1;
    } else if (door_side == DoorSide::RIGHT) { 
        snake_move = dir_left;
        queued_direction = dir_left;
        spawn_pos.x -= 1;
    } else if (door_side == DoorSide::UP) { 
        snake_move = dir_down;
        queued_direction = dir_down;
        spawn_pos.y += 1;
    } else if (door_side == DoorSide::DOWN) { 
        snake_move = dir_up;
        queued_direction = dir_up;
        spawn_pos.y -= 1;
    }
    EnterAt(spawn_pos, snake_move);
}

void Snake::FaceDirection(direction facing) {
    snake_move = queued_direction = facing;
    has_queued_direction = false;
    movement_elapsed = 0;
}

void Snake::EnterAt(GridPosition spawn_pos, direction facing) {
    FaceDirection(facing);
    animation_elapsed = 0;
    frame_counter = 0;
    flip_frame = 1;
    unfold_steps = 0;
    for (auto& node : body) {
        node.CancelAttack();
        node.position = spawn_pos;
        node.cur_dir = node.pre_dir = facing;
        node.is_turn = false;
    }
}

void Snake::DrawSnakePart(const Texture2D& texture,Rectangle draw_sprite, Rectangle draw_pos,direction dir, Color tint) {
    Vector2 origin = {draw_pos.width/2, draw_pos.height/2};
    float rotation = 0;
    switch(dir) {
        case dir_down: 
            rotation = 90;
            break;
        case dir_up:
            rotation = -90;
            break;
        case dir_right:
            rotation = 0;
            break;
        case dir_left:
            rotation = 180;
            break;
        default:
            break;
    }
    DrawTexturePro(
        texture,
        draw_sprite,
        draw_pos,
        origin,
        rotation,
        tint
    );
}

void Snake::Draw(const GameTextures& textures) {



    for (int i=body.size()-1; i >= 0; i--) {
        const auto& node = body[i];

        if (node.ghost_time > 0.0f) {
            constexpr float blink_interval = 0.05f;
            float elapsed =
                Soldier::initial_ghost_time - node.ghost_time;

            int blink_phase = static_cast<int>(elapsed / blink_interval);

            if (blink_phase % 2 != 0) {
                continue;
            }
        }

        const Color tint = node.hp >= 3 ? WHITE : (node.hp == 2 ? BLUE : RED);

        // adding cell/2 due to define origin (cell/2, cell/2), function will re calculate the dest by decrease it position by cell/2, so we adding the cell/2 to offset that
        Rectangle draw_pos = 
        {   
            static_cast<float> (body[i].position.x * cellsize + cellsize/2.0f), 
            static_cast<float> (body[i].position.y * cellsize + cellsize/2.0f),
            static_cast<float> (cellsize),
            static_cast<float> (cellsize)
        };
        if (i==0) {
            Rectangle head_sprite = textures.GetSpriteRect(SpriteID::SNAKE_HEAD);
            head_sprite.height *= flip_frame;
            DrawSnakePart(textures.GetTexture(), head_sprite, draw_pos, body[i].cur_dir, tint);
        }
        // draw tail
        else if (i==body.size()-1) {
            Rectangle tail_sprite = textures.GetSpriteRect(SpriteID::SNAKE_TAIL);
            tail_sprite.height *= flip_frame;
            DrawSnakePart(textures.GetTexture(),tail_sprite, draw_pos, body[i].cur_dir, tint);
        }
        else if (body[i].is_turn) {
            Rectangle turn_sprite = textures.GetSpriteRect(SpriteID::SNAKE_TURN);
            if ((body[i].pre_dir == dir_right && body[i].cur_dir == dir_down) ||
                (body[i].pre_dir == dir_up && body[i].cur_dir == dir_left)) {
                    DrawSnakePart(textures.GetTexture(),turn_sprite, draw_pos, dir_right, tint);
            } else if ((body[i].pre_dir == dir_right && body[i].cur_dir == dir_up) ||
                (body[i].pre_dir == dir_down && body[i].cur_dir == dir_left)) {
                    DrawSnakePart(textures.GetTexture(),turn_sprite, draw_pos, dir_down, tint);
            } else if ((body[i].pre_dir == dir_down && body[i].cur_dir == dir_right) ||
                (body[i].pre_dir == dir_left && body[i].cur_dir == dir_up)) {
                    DrawSnakePart(textures.GetTexture(),turn_sprite, draw_pos, dir_left, tint);
            } else if ((body[i].pre_dir == dir_left && body[i].cur_dir == dir_down) ||
                (body[i].pre_dir == dir_up && body[i].cur_dir == dir_right)) {
                    DrawSnakePart(textures.GetTexture(),turn_sprite, draw_pos, dir_up, tint);
                }
        }
        // draw body
        else {
            Rectangle body_sprite = textures.GetSpriteRect(SpriteID::SNAKE_BODY);
            body_sprite.height *= flip_frame;
            DrawSnakePart(textures.GetTexture(),body_sprite, draw_pos, body[i].cur_dir, tint);
        }
        // draw turn body  
        // std::cout << "body turn[" << i<< "] " << body[i].is_turn << std::endl;
    }   
}

std::vector<Soldier> Snake::DetachSoldier(int dead_index) {
    if (dead_index <= 0 ||
        dead_index >= static_cast<int>(body.size()))
    {
        return {};
    }

    // Preserve followers before removing the casualty and its rear section.
    std::vector<Soldier> detached(body.begin() + dead_index + 1, body.end());
    for (auto& soldier : detached) soldier.CancelAttack();
    body.resize(static_cast<std::size_t>(dead_index));
    return detached;
}

bool Snake::DetachFollower(std::size_t index, Soldier& detached) {
    if (index == 0 || index >= body.size()) return false;
    detached = body[index];
    detached.CancelAttack();
    body.erase(body.begin() + index);
    return true;
}

void Snake::ReadInput() {
    direction requested_direction;
    if (IsKeyPressed(KEY_RIGHT)){
        requested_direction = dir_right;
    }
    else if (IsKeyPressed(KEY_LEFT)) {
        requested_direction = dir_left;
    }
    else if (IsKeyPressed(KEY_UP)){
        requested_direction = dir_up;
    }
    else if (IsKeyPressed(KEY_DOWN)) {
        requested_direction = dir_down;
    } else {
        return;
    }
    bool current_is_horizontal = 
        snake_move == dir_left ||
        snake_move == dir_right;
    bool requested_is_horizontal =
        requested_direction == dir_left ||
        requested_direction == dir_right;
    if (current_is_horizontal == requested_is_horizontal)
    {
        return;
    }

    queued_direction = requested_direction;
    has_queued_direction = true;
}

void Snake::MoveSnake() {
    if (body.empty()) {
        return;
    }
    // snake_body new_head = body.front();
    // body.pop_back();
    // body.insert(body.begin(), new_head);
    for (std::size_t i = body.size() - 1; i > 0; --i) {
        body[i].position = body[i - 1].position;
        body[i].cur_dir = body[i - 1].cur_dir;
        body[i].pre_dir = body[i - 1].pre_dir;
        body[i].is_turn = body[i - 1].is_turn;
    }


    body.front().is_turn = false;
    if (IsUnfolding()|| IsInvicible()) {
        ++unfold_steps; // snake make a valid move, increase unfold_step
    }
    switch (snake_move) {
        case dir_up:
            body.front().position.y -= 1;
            break;
        case dir_down:
            body.front().position.y += 1;
            break;
        case dir_left:
            body.front().position.x -= 1;
            break;
        case dir_right:
            body.front().position.x += 1;
            break;
        default:
            break;
    }
    body.front().cur_dir = snake_move;
}


void Snake::Grow(SoldierType type) {
    if (!HasFollowerCapacity()) return;
    Soldier new_node(type);
    const Soldier& last = body.back();
    new_node.position = last.position;
    new_node.cur_dir = last.cur_dir;
    new_node.pre_dir = last.pre_dir;
    new_node.is_turn = last.is_turn;
    new_node.has_joined_squad = true;
    body.push_back(new_node);
}

bool Snake::AttachSoldier(const Soldier& soldier) {
    if (!HasFollowerCapacity() || soldier.hp <= 0) {
        return false;
    }

    // Preserve the rescued soldier; copy only how it joins the following line.
    Soldier rescued = soldier;
    rescued.CancelAttack();
    rescued.has_joined_squad = true;
    const Soldier& last = body.back();
    rescued.position = last.position;
    rescued.cur_dir = last.cur_dir;
    rescued.pre_dir = last.pre_dir;
    rescued.is_turn = last.is_turn;
    body.push_back(rescued);
    return true;
}

std::size_t Snake::GetFollowerCount() const {
    return body.empty() ? 0 : body.size() - 1;
}

bool Snake::HasFollowerCapacity() const {
    return !IsDead() && GetFollowerCount() < max_followers;
}

// snakestate snake::CheckSnakeState(gamestate &gamestate, food &food) {
// void Snake::CheckSnakeState() {
//     // check hit wall
//     if (body.front().position.x > cellcount_width ||
//         body.front().position.x < 0 ||
//         body.front().position.y > cellcount_height ||
//         body.front().position.y < 0
//     ) {
//         // gamestate.currentScreen = GAMEOVER;

//     }
//     // check hit itslef -> cut tail
//     for (unsigned int i=1; i < body.size(); i++) {
//         if (body.front().position == body[i].position) {
//             // std::cout << 'cut index:' << i << std::endl;
//             DetachSoldier(i);
//             break;
//         }
//     }
// }

void Snake::FixedUpdateAnimation(float delta_time) {
    animation_elapsed += delta_time;

    if (animation_elapsed >= animation_interval)
    {
        animation_elapsed -= animation_interval;
        flip_frame *= -1;
    }
}

bool Snake::UpdateMovement(float delta_time) {
    movement_elapsed += delta_time;

    if (movement_elapsed < movement_interval) {
        return false;
    }

    movement_elapsed -= movement_interval;

    if (has_queued_direction) {
        snake_move = queued_direction;
        has_queued_direction = false;

        body.front().pre_dir = body.front().cur_dir;
        body.front().cur_dir = snake_move;
        body.front().is_turn = true;
    }

    MoveSnake();
    // CheckSnakeState();

    return true;
}

void Snake::SetMovementInterval(float interval) {
    if (interval > 0.0f)
    {
        movement_interval = interval;
    }
}

std::vector<Soldier> Snake::DamageNode(GridPosition position, int damage) {
    if (damage <= 0 || IsDead()) return {};
    if (IsInvicible()) return {};
    
    // search snake node at position to damage
    for(std::size_t i = 0; i<body.size(); i++) {
        if (body[i].position == position) {
            // check if in ghost phase
            if (body[i].ghost_time > 0) break;
            if (body[i].shield_charge) {
                body[i].shield_charge = false;
                body[i].ghost_time = Soldier::initial_ghost_time;
                break;
            }
            body[i].hp -= damage;
            body[i].ghost_time = Soldier::initial_ghost_time;
            double current_time = GetTime();
            TraceLog(LOG_ERROR,"damage snake node %d, remain %d, time: %f", static_cast<int>(i), body[i].hp, current_time
            ); 
            // Keep the leader on death; only followers can detach.
            if (body[i].hp <= 0 && i > 0) {
                return DetachSoldier(static_cast<int>(i));
            }
            break;
        }
    }
    return {};
}

bool Snake::IsDead() const {
    return body.empty() || body.front().hp <= 0;
}

bool Snake::IsUnfolding() {
    return unfold_steps < static_cast<int>(body.size()) - 1;
}


bool Snake::IsInvicible() const {
    return unfold_steps < 2;
}

GridPosition Snake::GetHeadPosition() const {
    return body.front().position;
}

void Snake::ReduceGhostTime(float delta_time) {
    for (auto& node : body) {
        if (node.ghost_time > 0.0f) {
            node.ghost_time =
                std::max(0.0f, node.ghost_time - delta_time);
        }
    }
}
