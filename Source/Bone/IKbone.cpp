#include "IKbone.h"
#include <algorithm>

void IKbone::ComputeWorldTransform(Model::Node* node,const DirectX::XMFLOAT4X4& modelWorld)
{
    DirectX::XMMATRIX ModelWorld = XMLoadFloat4x4(&modelWorld);

    DirectX::XMMATRIX S =
        DirectX::XMMatrixScaling(
            node->scale.x,
            node->scale.y,
            node->scale.z);

    DirectX::XMMATRIX R =
        DirectX::XMMatrixRotationQuaternion(XMLoadFloat4(&node->rotation));

    DirectX::XMMATRIX T =
        DirectX::XMMatrixTranslation(
            node->position.x,
            node->position.y,
            node->position.z);

    DirectX::XMMATRIX Local = S * R * T;

    DirectX::XMMATRIX ParentGlobal;

    if (node->parent)
        ParentGlobal = XMLoadFloat4x4(&node->parent->globalTransform);
    else
        ParentGlobal = DirectX::XMMatrixIdentity();

    DirectX::XMMATRIX Global = Local * ParentGlobal;

    DirectX::XMMATRIX World = Global * ModelWorld;

    DirectX::XMStoreFloat4x4(&node->localTransform, Local);
    DirectX::XMStoreFloat4x4(&node->globalTransform, Global);
    DirectX::XMStoreFloat4x4(&node->worldTransform, World);

    for (Model::Node* child : node->children)
    {
        ComputeWorldTransform(child, modelWorld);
    }
}


